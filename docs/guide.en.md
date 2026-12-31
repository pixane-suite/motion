*Version 0.4.0 — **still in progress**: features are still coming, and defects may remain.*

## Installing

The installer **Pixane-Motion-Setup-x.y.z-64bits.exe** puts Pixane Motion in `Pixane\Pixane Motion` (the `Pixane`
folder gathers the Suite), for you only (no administrator rights) or for all users. Options: desktop icon, **open
.pixmot projects** with a double-click, interface size. Nothing is downloaded. A new version installs over the old
one and keeps your settings. When uninstalling, settings and the work folder are deleted only if you ask; your
projects and exports are never touched.

## The window

- **Viewer** (centre): the composition's image at the playhead time. Below the image: start, previous frame,
  **play / pause** (Space), next frame, end, the time (hours:minutes:seconds.frame), the **preview quality** (full,
  half, quarter: faster) and the button that fits the whole composition in the window. During playback, the next
  frames are computed ahead, on the side: the window stays free and the sound goes on; if a composition is too heavy
  for real time, frames are skipped (then lower the preview quality).
- **PROJECT** (left): the project's compositions (double-click to open one) and the imported media (double-click to
  make a layer from it again).
- **PROPERTIES** (right): everything you can set on the chosen layer, sorted into **cards** (Position and size, Effects, Masks,
  Animations…). One click opens a card and closes the others. A layer you add opens its own card (Shape, Text, Light…). A **coloured dot** marks the cards where something has been set.
  **Search for a setting…** (at the top) opens only what contains those letters. In Effects, Masks and Animations, each item is one line:
  a click opens its settings, the eye shows or hides it, ✕ removes it; drag ⠿ to change the order of the effects.
- **TIMELINE** (bottom): one row per layer, with its duration bar.
- **PC usage** (in the middle of the bottom bar): gauges for the processor (CPU), the graphics card (GPU), its memory
  (VRAM) and the PC memory (RAM), measured every second; green up to 60 %, orange up to 85 %, red above. Details in the
  tooltip; can be hidden in **View > Show PC usage**.

Each panel can be moved, detached or closed; **View > Panels** brings them back. Pixane Motion remembers where they
are.

**Toolbar** (under the menus): open, save, undo, redo, import, export, new text, new shape. **View > Customize the
toolbar…** (or right-click the bar): on the left all the menu commands, on the right those of the bar in order;
**Add →** (or double-click), **← Remove**, **Move up / Move down**, **Add a separator**, **Default**. The choice is
kept, even when changing language. Each command has its own icon: the bar only shows icons, the name appears when the
mouse goes over it.

**Options bar** (just below): the everyday settings of the current tool or the selected layer. It changes by itself:

- **text**: font, size, bold, italic, alignment, spacing, color, stroke;
- **shape**: size, fill, stroke and its width, rounded corners;
- **any visible layer**: position, scale, angle, opacity, alignment in the picture;
- **Rectangle and Ellipse tools**: draw **a mask** or **a new shape** (automatic: a mask if a layer is selected); the next shape
  gets the colors, stroke and corners set here;
- **pen**: close the path, finish, smooth point or corner, remove a point; on a mask: invert, feather;
- **brush** (drawing layer): size, softness, color, eraser;
- **Zoom and Hand**: fit, 50, 100, 200%; **Rotation**: exact angle, quarter turns, straighten; **Anchor point**: coordinates and
  nine ready-made places.

Several selected layers of the same kind are changed together. An animated value gets a keyframe at the current time. In a narrow
window, the arrow at the end of the bar shows the rest. **View > Options bar** hides it; the PROPERTIES panel keeps every setting.

**Panels**: drag a title to move a panel, detach it or stack it on another. **View > Panel layouts**: **Save the layout…**, get it
back in one click, or return to the **Starting layout**.

## Projects and compositions

- A project is a **.pixmot** file. **File > Save** (Ctrl+S), **Save as…** (Ctrl+Shift+S), **Open…** (Ctrl+O),
  **New project** (Ctrl+N), **Close project** (Ctrl+W). Imported images are not copied into it: the project remembers where they are.
- A **composition** is an animation: its size, frames per second, duration and background colour,
  or a **transparent background** (check box in the window): a checkerboard then shows what is empty. Choose it for a title or
  a logo to place over a video; exported to MP4, which does not keep transparency, the empty part becomes black.
  **Composition > New composition…** (Ctrl+Shift+N) or **Composition settings…** (Ctrl+K): ready-made formats (HD 1080p,
  4K, 720p, vertical for social media, square, portrait 4:5) or any size.
- **Colours** (in the composition settings): **8 bits** (usual, fastest), **16 bits** (very soft gradients and fades
  without "steps") or **32-bit float** (lights can go beyond white: two white layers in **Add** mode make "twice the
  white", kept up to the **OpenEXR** export). Layers are drawn, faded and blended at this precision; **effects** still
  work in 8 bits (under an adjustment layer, precision goes back to 8 bits). Then export as 16-bit PNG / TIFF / DPX or
  OpenEXR to keep the difference.
- A project can have several compositions; a composition can contain another one as a layer (see *Precompose*).

### The PROJECT panel

- **Drag a file** from Explorer into PROJECT: it is added to the project, without making a layer. **Double-click** it (or drag it into
  the image or the timeline): a layer. Dropped directly in the image or the timeline, a file becomes a layer at once; a **.pixmot**
  project opens.
- **Folders**: button at the bottom or right-click; drag items into them.
- **F2** (or right-click): rename, in the project only. **Delete**: remove from the project; the file stays on the disk.
- Right-click > **Replace with another file…**: everywhere it is used, with the same animations and effects. A file that was moved
  is shown **in red**: double-click to show where it is; those in the same folder are found at the same time.
- Clicking a file shows its first image, size, frames per second and duration, at the bottom of PROJECT.
- Right-click a video > **Choose a clip…**: watch it, mark the start (I) and the end (O), then **Place in the composition**: the clip starts at the
  playhead. **Push what follows** box: the other layers start after it (those it crosses are cut).
- Right-click a composition > **Duplicate the composition**: an independent copy.
- Right-click a video or an image > **New composition from this file**: same size, frames per second and duration.
- A composition dragged into the image becomes a layer of the open composition.

## Layers

**Layer > New**:
- **Add a font**: **File > Add a font…**, or the **+** button next to the **Font** list. Choose one or more .ttf, .otf or .ttc
  files, or the downloaded **.zip** as it is. The font is installed for your Windows account: it can be used in other
  applications too, and is removed in **Windows Settings > Personalisation > Fonts**.
- **Text** (Ctrl+T): type the text in PROPERTIES (several lines allowed), with the font, bold, italic, alignment,
  size, letter spacing, colour and a stroke.
- **Shape** (Ctrl+Shift+F): rectangle (rounded corners), ellipse, polygon, star (number of points, inner depth);
  fill and stroke.
- **Solid colour**: a flat colour of the chosen size.
- **Null object**: invisible, it is used as a **parent** to guide other layers. A layer keeps its place on screen when
  you choose (or remove) its parent.
- **Effects layer**: its effects apply to everything below it. With a **mask**, they only act inside the mask (blur a number
  plate, brighten a face…); its feather softens the edge.

**File > Import…** (Ctrl+I) adds an **image** as a layer (scaled down to the composition size if it is larger).

In the **timeline**:
- **time display**: right-click the ruler > **Time display** (or Preferences > Display): **seconds** (1 – 1.50 – 2),
  **seconds and frames** (1 s, 12 f, 1 s 12 f: "f" = frames, to cut on an exact frame) or **frame number**; Pixane Motion asks at first launch; the project and the keyframes do not change;
- the **top** layer is in front of the others; **drag its name** up or down to change the order;
- **◉** hides or shows the layer, **S** (solo) shows only it, the **padlock** prevents changes;
- **double-click the name** (or **F2**): rename; **right-click**: rename, label color, replace the file, align…
- **I** and **O**: go to the start, to the end of the selected layer; **Shift+I** and **Shift+O**: the layer starts, or ends, at the playhead (it is trimmed);
- **Ctrl+Shift+I** and **Ctrl+Shift+O**: the layer **moves** (with its keyframes) so that its start, or its end, reaches the playhead;
- **▸** unfolds the layer to see its properties and their keyframes;
- **drag the bar** to move the layer in time (with its keyframes); **drag an end** to shorten or lengthen it.

**Edit**: **Duplicate** (Ctrl+D), **Split layer here** (Ctrl+Shift+D, at the playhead), **Delete** (Del).
**Composition > Precompose the chosen layers** (Ctrl+Shift+C) puts them into a new composition, which replaces
them with a single layer.

## Ready-made templates

**Layer > New > Template** puts a ready-made animation at the playhead:

- **Lower thirds** (name and role, bottom left): sliding bar, or drawn line;
- **Titles**: centred title with subtitle, chapter title (number and title);
- **Logo**: bouncing reveal with a ring and rays;
- **Transitions**: colour wipes, opening circle — put them above the cut between two shots; they cover the whole
  screen in their middle;
- **Social media**: a "Subscribe" button clicked by a pointer.

**Texts** and **colours** are changed in PROPERTIES (published values), without opening the template; double-click
its composition in PROJECT to change everything (speed, places, font…). The template takes the size of the open
composition.

## Colour grading

In **Add an effect > Colours**:

- **Colour wheels**: a hue and a brightness for **shadows**, **midtones** and **highlights** (bluish shadows and warm
  highlights, for example), and saturation. Shadows move without touching white, highlights without touching black;
- **Hue, saturation, lightness**: on all colours or only the reds, yellows, greens, cyans, blues or magentas (a bluer
  sky without touching faces); **Colourise** gives a single hue to the whole picture;
- **White balance**: give the colour of what should be white or grey (a wall, a sheet of paper); the whole picture
  is corrected;
- **LUT (.cube file)**: a "look" prepared elsewhere (3D or 1D .cube files, very common), with its strength;
- **Colorama**: replaces colours by brightness with a gradient of three colours; animating the **offset** makes the
  colours cycle;
- **Levels** and **Curves**: on the three channels or only one (red, green or blue); several curves in a row to set
  each channel;
- and still: brightness / contrast / saturation, temperature, tint, cinema grading, threshold, black and white.

## Green screen (keying)

On a video shot in front of a green (or blue) screen: **Add an effect > Green screen and cut-out > Keying**. The
background becomes transparent, even when unevenly lit; the layers below show in its place.

- **Screen colour**: green by default; choose your screen colour (blue, or another);
- **Keep / Remove**: below "Keep" is the subject (opaque); above "Remove" is the background (transparent); in between,
  hair, veils and motion blur stay half transparent;
- **Remove the spill**: removes the green thrown by the screen on edges, skin and hair; "Keep the light" gives this
  light back as grey so it does not get darker; gentle or strong limit;
- **Shrink / grow the edges**, **Soften the edges**, **Clean the matte** (small leftovers in the background or holes in
  the subject);
- **Show > Matte (black and white)**: white = kept, black = removed; the best way to set the two thresholds.

To remove what goes beyond the screen (light stands, studio edges), add a **mask** around the subject.

## Particles: fire, smoke, snow, explosion…

**Layer > New > Particles** creates a transparent layer with a ready-made model:

- **Fire**: flames, rising smoke and embers (three systems put together, each one adjustable);
- **Smoke**: a plume rising in swirls and widening;
- **Sparks**: glowing streaks falling and bouncing on the ground;
- **Explosion**: flash, fireball, glowing debris then a smoke cloud (starts at the playhead);
- **Snow** and **Rain**: already in place from the first frame; close flakes are large and blurred, drops splash on
  the ground;
- **Magic dust**, **Confetti** (flipping as they fall);
- **Disintegration**: the chosen layer (text, logo) is erased from left to right and turns to dust of its own
  colours, from the playhead.

All settings are in PROPERTIES (or **Add an effect > Particles** on any layer): **emission** (continuous or burst,
start, duration), **emitter** (point, line, circle, rectangle, layer pixels; place and size can be animated),
**direction**, **spread** and **speed**, **gravity** (negative: it rises, like smoke), **wind**, **air resistance**,
**swirls** (the motion of smoke), **ground** (bounce, stop, splashes), **life**, **look** (disc, spark, smoke, flame,
snowflake, drop, confetti, bokeh), size and its change over life, **three colours** (birth, middle, end), **light**
(particles add up like light, then fade out: fire → smoke), **glow**, **flicker**, **motion blur**, **depth**
(perspective) and **variant** (another draw).

Each frame is computed from the start: the result is the same in the preview and in the export, and a particle does
not "jump" when the rate changes over time.

## Interactive web page

**File > Export as an interactive web page…**: a single **.html** file with the animation (Lottie format) and its
small player, to open in a browser or put as it is on a website. It **plays**:

- **when the page loads** (looping if you want);
- **when it appears on screen** (looping, or only once);
- **on mouse hover**: it moves forward, and goes back when the mouse leaves (an animated button);
- **on click**: there and back at each click; or, with **stops** (e.g. "1; 2.5"), from one step to the next at each
  click, then back to the start (states: menu closed / open…). It can also be driven from the keyboard (Enter,
  Space);
- **following the page scrolling**: from the start when it comes in at the bottom to the end when it leaves at the
  top;
- **following the mouse**, from left to right.

**Transparent background**: without the composition background, to sit on the site's colour. If the visitor's
computer asks for reduced motion (accessibility setting), the page shows the final picture without animating. What
Lottie cannot do (effects, videos, 3D…) is reported, as for the Lottie export.

## Scripts

A script is a small **JavaScript** program (.js file) that does a repetitive job in one click: shifting fifty layers,
making a countdown, placing elements at random… **Scripts** menu:

- **Examples**: three scripts included (staggered layers, countdown, random placement);
- **My scripts**: the .js files of the *Documents\Pixane Motion\Scripts* folder;
- **Open the scripts folder**: opens it, with a copy of the examples to change freely;
- **Run a script…**: a .js file from elsewhere.

The first line of the file gives its name in the menu: `// Nom français | English name`. A script works on a copy of
the project: if it stops on an error, nothing is changed (the message says which one and on which line); if it
succeeds, **Ctrl+Z** undoes all its work at once. An endless loop is stopped after 20 s. Only use scripts whose
author you know.

What the script can do, with the `motion` object (a layer is given by its id or its name; function and field names
are in French):

| Function | Role |
|---|---|
| `motion.temps()` | playhead time (seconds) |
| `motion.composition()` | `{id, nom, largeur, hauteur, ips, duree}` (name, width, height, fps, duration) |
| `motion.calques()` | list of `{id, nom, genre}`, top to bottom |
| `motion.choisis()` | ids of the chosen layers |
| `motion.proprietes(layer)` | property names (`position`, `echelle` scale, `rotation`, `opacite` opacity…) |
| `motion.valeur(layer, property, time?)` | value (number or array) |
| `motion.poser(layer, property, value, time?)` | sets the value (or the key at that time) |
| `motion.cle(layer, property, time, value, speed?)` | keyframe; speed: `lineaire`, `douce` (ease), `entree`, `sortie`, `rebond` (bounce), `elastique`, `maintien` (hold) |
| `motion.effacerCles(layer, property)` | removes the animation |
| `motion.lire(layer, field)` / `motion.regler(layer, field, value)` | `nom`, `texte`, `couleur`, `visible`, `entree`, `sortie`, `debut`, `police` (font), `parent` |
| `motion.nouveauCalque(kind, name?)` | `couleur` (solid), `texte`, `forme` (shape), `nul`, `dessin` (drawing), `camera`; returns the id |
| `motion.dupliquer(layer)` / `motion.supprimer(layer)` | copies / removes a layer |
| `motion.decaler(layer, seconds)` | the whole layer later (keys included) |
| `motion.comportement(layer, name, time?)` | adds a behaviour (by its French name: `Flotter`, `Battement`…) |
| `motion.prereglage(name, [layers], time?)` | applies a preset of the gallery (by its French name: `Or massif`, `Flash blanc`…) |
| `motion.choisir([layers])` | layers chosen at the end |
| `motion.ecrire(text)` | message shown at the end |
| `motion.projetJson()` / `motion.remplacerProjet(object)` | the whole project (.pixmot format), for advanced cases |

Example: `motion.cle("Title", "opacite", 0, 0); motion.cle("Title", "opacite", 1, 100, "douce");`

## SVG drawings and Lottie animations

**File > Import…** (or drag the file) also accepts:

- an **SVG drawing** (.svg): Pixane Motion asks **Editable shapes** or **Image**. As shapes, each drawn element (paths,
  rectangles, circles, ellipses, lines, polygons) becomes a **pen-drawn shape** layer, with its fill, stroke, gradient
  (two colours) and opacity; groups and their rotations are applied, texts become text layers. Everything arrives in
  a new composition the size of the drawing (a small drawing, an icon, is enlarged to stay sharp). Each shape can then
  be animated like any other (stroke that draws itself, modifiers, morphing…).
- a **Lottie animation** (.json exported from Bodymovin, an animation website or Pixane Motion itself): each layer
  becomes an editable layer, **with its keyframes and their speeds**: shapes (paths, rectangles, ellipses, stars, trim
  paths, rounded corners), solid colours, images (even embedded in the file), texts, null objects, parents, masks,
  mattes and nested compositions. An animated colour becomes an animated “Fill with a colour” effect.

Whatever has no equivalent is listed at the end of the import (“Good to know” window): gradients with more than two
colours (the first and last are kept), repeaters (use **Copies**), merge paths, skew, Lottie text animators, SVG
patterns and clip paths, reused SVG elements (use).

## Title template for Pixane Video

**File > Save as title template for Pixane Video…**: the open composition (with the whole project) is stored, with a
thumbnail, in the Suite's shared folder (`%LOCALAPPDATA%\Pixane\modeles-titres`). In Pixane Video, **Sequence >
Pixane Motion titles…** shows it; a double-click places it at the playhead. Its **published values** (a layer's
“Publish a value” button: text, colours, position…) are then adjusted in Pixane Video, without opening Pixane Motion:
the same credits or lower third can be reused for each video. A template with the same name is replaced (Pixane
Motion asks first).

The template is **a single file**: its pictures, sounds and videos are stored inside (100 MB in all), so you can give it to
someone, who adds it in Pixane Video with **Add a template…**. For a lower third that is easy to fill in, publish the
**logo**, the **font**, the **colours** and the text **fields** (see “Published values”).

## Poster or PSD: layers and automatic animation

**File > Import a PSD as layers…** (or drop a .psd, then **Each layer**): each layer of the Photoshop document becomes
an image at its place, in a new composition the size of the document (put in the open composition; double-click it
in PROJECT to open it). Kept: names, opacity, hidden layers (and those of hidden groups), common blending modes.
8-bit documents, RGB or greyscale. Photoshop adjustment layers and effects are not kept; texts come as pictures.

**Animation > Animate automatically (poster, PSD)**: each element of the composition gets an entrance, in reading
order (top to bottom, left to right), one after the other from the playhead:

- the **background** (covering almost the whole picture) fades in then slowly zooms;
- a **text**: rising letters;
- a **small element** (logo, badge): bounces in;
- a **large element**: slides in from the nearest edge, fading in.

What is already animated is left alone; with several layers chosen, only those are animated. Everything can then be
changed as usual (keyframes), or Ctrl+Z.

## Videos and sounds

**File > Import…** (Ctrl+I) accepts images, **videos** (MP4, MOV, MKV, WebM, AVI, MXF, MTS, WMV, animated GIF…) and
**sounds** (WAV, MP3, M4A, FLAC, Ogg, Opus, AIFF…). Each file becomes a layer, placed at the start of the composition:

- a **video** shows frame by frame, at the right time, even when going backwards; videos filmed on a phone are turned
  upright, and the **transparency** of ProRes 4444, WebM VP9 / VP8 and QuickTime Animation videos is kept;
- a **sound** has no image: it appears in the timeline, without transformation.

The **Audio** group in PROPERTIES sets the **Volume** in dB (0 = unchanged, −60 = muted, up to +24); it can be
animated with the stopwatch, to fade the sound in or out. The volume of a nested composition sets all its sound.
**Sound on** mutes or unmutes a layer. Sound is heard **during playback** and goes into **exports**.

The **Time** group in PROPERTIES (video, sound, nested composition):

- **Speed** in %: 50 % = half-speed slow motion, 200 % = twice as fast. The layer's duration adapts (the first frame
  stays the same) and the sound follows, lower or higher;
- **Reverse playback**: the visible part of the layer is played backwards, sound included;
- **Time remapping**: the **source time** shown at each instant becomes an animatable value, with two keyframes to
  start (same movement as before). Add keys for gradual slow motion, a rewind or a freeze frame ("Hold (jump)" speed);
- **Freeze the frame here**: the layer shows the frame at the playhead for its whole duration.

The bar of a video or sound layer shows the **waveform** of its sound in the timeline (volume included: it grows or
shrinks with it); it appears a moment after importing, the time to read the sound.

**Preferences > Preview > Compute 3D on the graphics card** (ticked by default): 3D objects, their shadows and their reflections
are drawn by the graphics card, both in the preview and when exporting. It is several times faster and the image is the same.
If the card is not suitable, the processor takes over by itself.

**View > Decode videos with the graphics card**: videos are read by the graphics card instead of the processor.
Useful if the processor is not powerful; on a recent processor it is often faster to leave it unchecked (the default).
Applies to videos opened afterwards, and to exports.

## Controlling Pixane Motion with an AI assistant

An AI assistant (Claude Code, Claude Desktop or any other software that speaks **MCP**, an open protocol) can animate for
you: "add the title Holidays 2026 in yellow, center it, make it bounce in, then export to MP4".

- **Edit > Preferences > Artificial intelligence**: **Connect to Claude Code**, **Claude Desktop**, **Codex**, **Gemini CLI** or
  **LM Studio**. Pixane Motion registers itself in the assistant (the rest of its configuration is kept, with a copy ending in
  `.avant-pixane`) and ticks **Let an AI assistant control Pixane Motion** (off at first). Click **OK**, then restart the
  assistant. This is done only once. Another assistant: **Copy the installation text**.
- Even simpler: **Scripts > Open Claude Code (AI assistant)** opens it in a terminal, already connected. Claude Code must be
  installed (a Claude account is needed). It always opens in the same folder, where it finds its memory and conversations:
  **Claude Code folder**, in the same Preferences (at first, the projects folder).
- During installation, the box **Connect Pixane Motion to the AI assistants installed on this PC** does the same.
- At the bottom of the window, the **AI assistant** badge: grey (not connected), orange (starting), green (connected), red (problem).
- Pixane Motion must be open. The connection only works **on this computer**, protected by a random key. Pixane Motion sends
  nothing over the Internet; what you tell the assistant (and the images it looks at) follows the rules of the assistant you chose.
- It can: read the project, **see an image** of the composition, add and set layers, keyframes, effects and ready-made animations,
  align, distribute, import or replace a file, create a composition, run a script, save and export. It only undoes **its own**
  changes, never replaces an existing file and does not open another project if yours is not saved.
- **Everything stays under your control**: every change goes into the history (Ctrl+Z) and into the **Assistant's changes** panel.
  **Keep** accepts them; **Refuse all** puts the project back as it was before the first one.

## Recent projects, automatic saving, Preferences

- **File > Recent projects**: the last 12 projects opened or saved.
- **Automatic saving**: every minute (adjustable), a copy of the changed project is kept. If Pixane Motion does not
  close normally (crash, power cut), it offers to **recover** it at the next start; the recovered project must be
  saved.
- **Edit > Preferences** (Ctrl+,): the sections are on the left, the chosen page on the right (the window opens
  again on the last section seen):
  - **Display**: language, with **Translate Pixane Motion into another language** unfolding below it (see below);
    theme; **font** and **text size** (9 to 28 points; empty font: Segoe UI, the Pixane one), applied right away in
    every window; **interface size** (75 to 200 %, it enlarges everything; language and interface size change at
    the next start);
  - **Preview**: starting preview quality, decoding videos with the graphics card;
  - **Folders**: projects, exports, automatic saves, work (with its size and **Empty**);
  - **Artificial intelligence**: **AI power**. *Minimum*: processor and graphics card limited, about twice as slow, the
    computer stays usable; *Normal*: full speed, other programs go first; *Maximum*: the fastest, other programs may slow
    down. This choice applies to the whole Suite and changes at once, even during a calculation;
  - **Saving**: every 1, 2, 5 or 10 minutes, or never; clear the recent projects list;
  - **Updates**: check at start-up.
- **During a calculation** (music beat, 3D camera) you can still look at the composition: wheel to zoom, drag to move it,
  scroll the timeline. Anything that changes the project waits until the end.
- Working windows have **minimize / maximize / close** buttons; minimizing one minimizes all of Pixane Motion.

## Languages and translations

French and English are complete; other languages, translated by users, are added to the list on their own (**View >
Language** or Preferences > Display) with their translated share ("Nederlands — 87 %"): a text they do not have yet is
shown in English. At the first start, Pixane Motion uses the language of Windows if it has it, English otherwise. The
guide and the licence stay in French or English (English for the other languages).

**Translating Pixane Motion into your language**, no programming needed: **Preferences > Display > Translate Pixane
Motion into another language** (click this title to unfold it)
1. Choose your language, then **Create the translation file…**: an Excel workbook (.xlsx) with three columns,
   Français, English and Translation (on a yellow background), which also opens in LibreOffice or Google Sheets. A
   language already started is taken up again: you complete it instead of starting from scratch.
2. Fill in the **Translation** column. Keep the markers **%1**, **%2**… and the **&** that underlines a menu letter as
   they are; leave the first row as it is (it keeps the language code).
3. **Load a translation to try it…**: damaged texts are left out (it tells you); at the next start, your language is
   shown with "(trial translation)", **on this PC only**. **Remove the trial translations** goes back to the languages
   supplied.
4. Send the workbook as an attachment to an **Issue** on the GitHub page of Pixane Motion: it will be added in a future
   version, and you will automatically be listed among the **helpers** ("About" and GitHub page), under the name or
   nickname you choose (never your e-mail address). A half-filled file is useful too. Only the author adds translations
   to the software.

## Help

**Help** menu: this **guide** (chapters on the left, search at the top), **Shortcuts** (F1), **Check for an update**
(on request, or at start-up if the box is ticked: the new version is downloaded, its signature checked, then it is
installed when you close the program), **About** (licence, third-party components, project page).

## Activity log

**Help > Activity log…**: what Pixane Motion does, day by day (with its export), in `%LOCALAPPDATA%\Pixane\logs`.
Always on, it records the essentials: startup and closing (version, Windows, language, processor, memory, graphics
card), projects opened and saved, imports, exports (duration, success or failure), updates, each error message shown
and video reading errors. If Pixane Motion **crashes**, or if its window **stops responding** for 10 seconds, it writes
there what each of its threads was doing. Kept **60 days and 50 MB** at most. **Nothing personal**, even in the file:
paths, addresses, names between quotes, file names, your account name and the PC name are replaced by `<chemin>`,
`<adresse>`, `<nom>`; a project is shown by an anonymous mark ("projet #3fa2"). **Nothing is sent** on its own.

The window shows the lines, the most recent at the top, **errors in red** and detail in grey, with boxes for each part
of the software, **Technical detail**, **Errors only**, a period (today, 7, 30 or 60 days) and a search (Ctrl+F); it
follows new lines live, and a chosen line is shown in full at the bottom.

- **Troubleshooting mode** (box at the bottom, until Pixane Motion is closed): also records each command with its key,
  menu or button, the answer given to questions, each imported file with its type and size (never its name), window
  freezes longer than 1.5 seconds, the memory every 5 minutes, FFmpeg messages and, when turned on, the environment and
  the saved settings. Over one day, detail stops at 25 MB.
- **Report a bug…**: prepares a report (summary, steps to reproduce, actual and expected result, frequency, environment,
  settings, folded log), copies it to the clipboard and opens GitHub's "New issue" page with the report in it (if it is
  too long, paste the full report with Ctrl+V). You read it again and click "Create" yourself: nothing is sent without
  you.

**Where can I see what happened?** Help > Activity log, box **Errors only**. **I found a bug**: turn on troubleshooting
mode, do again what causes the problem, then **Report a bug…**.

**Help > Prepare a report for the author…**: a .zip file on the **Desktop**, with what you write (what happened, your
opinion), the PC description (Windows, processor, memory, graphics cards and drivers, screens, installed Pixane
programs) and the logs of the last 7 days: programs of the Suite, installers, AI engine. No video or project; your Windows
account name and the PC name are replaced. **Nothing is sent**: open it to read it, then send it yourself (e-mail,
messaging, or attached to an Issue on GitHub).

## Aligning, distributing, guides

- **Align** (PROPERTIES, **Position and size** card, or **Layer > Align**): left, middle, right, top, bottom, or **exact center** (Ctrl+Shift+E).
  Relative to the composition, or the selected layers between themselves.
- **Distribute**: the same space between three or more selected layers, horizontally or vertically.
- **Layer > Fit to the composition**: whole, fill (the edges overflow) or stretch (distorts).
- **Reset** (in Transform, or the Layer menu): everything, or a single value.
- The **small arrows** of the fields (and the wheel) also change the value; durations move by 0.1 second.
- **Drag a value** left or right with the mouse to change it (Shift: ten times faster; Ctrl: more precise). A simple click lets you type it.
- **Corners of a layer**, in the image: the size keeps its proportions; with **Ctrl**, width and height change separately.
- **Time ruler**: every second is numbered (the number sits above its tick), every half second has a tick (when there is a frame there). Zoom in (Ctrl + wheel) and the parts of a second appear in between,
  only where there is a frame, so where the playhead can stop: 0.25 – 0.50 at 24 frames per second, 0.20 – 0.40 at 25, 0.10 – 0.20 at 30; closest in, every frame.
  In the "Seconds and frames" display, they are the frames, down to every single one: "4 s 20 f" means 4 seconds and 20 frames.
- **Selecting several layers** in the timeline: click the first one, **Shift + click** the last one (all those in between);
  **Ctrl + click** adds or removes one.
- **Several layers selected**: a value changed in Transform (or the opacity) changes for all of them. For the position, only the width or the
  height: each keeps the other.
- **P**, **S**, **R**, **T**, **A**: the timeline shows only the position, scale, rotation, opacity or anchor point of the selected layers. The same
  key folds them.
- **Mouse tools** (View menu): **V** select and move, **H** hand (move the view), **Z** zoom (draw around a part of the image; click: closer,
  Alt + click: further), **W** rotation (drag anywhere; Shift: by 15°), **Q** rectangle and **Shift+Q** ellipse (drag in the image: a mask on the
  selected layer, or a new shape if no layer is selected; Shift: square, circle), **Y** anchor point (drag it in the image: the layer does not move; it snaps to the middle and the corners, Ctrl: free).
  Esc goes back to V. **Ctrl+Alt+Home**: anchor point in the middle of the layer.
- **Shift** while dragging the playhead or an edge of the work area: it snaps to keyframes, layer edges and markers.
- **Right-click a value**: copy it, paste it on another layer, reset it, clear all its keyframes.
- **Scale**: the link keeps the proportions; release it to change only the width or the height.
- **Remove isolated dots**: the small specks left in the background, away from the subject, disappear; the value is the size of
  the largest speck to remove (10 = 10 × 10 pixels). The edges of the subject and the hair do not change;
- **View > Rulers and guides** (Ctrl+R): **drag from a ruler** to place a guide, drag it to move it, bring it back onto the ruler to
  remove it. **Lock guides**, **Remove all guides**.
- **Snapping (magnet)** (Ctrl+Shift+A): a dragged layer sticks to the edges and the middle of the image, to the guides and to the
  other layers; pink lines show it. Also in the timeline. **Ctrl** while dragging: no magnet.
- **Rule-of-thirds grid** and **Title-safe areas**: only in the preview, never exported.
- **Arrow keys** (in the image): one pixel; with **Shift**: ten.

## Placing with the mouse

In the viewer, a click chooses the layer under the mouse (Ctrl+click: several).
- **drag** the layer to move it (**Shift**: horizontally or vertically only);
- **drag a corner** to make it bigger or smaller;
- **drag the circle above** to rotate it (**Shift**: by 15°);
- the **wheel**, **Ctrl+=** and **Ctrl+-** zoom where the mouse is; the **middle button** (or **Alt** + drag) moves the view.

The small crossed circle is the **anchor point**: the layer rotates and scales around it.

**Motion path**: when the position is animated, its path is drawn dotted, with a small square for each keyframe.
- **drag a square** to move this point of the path (if the layer sits on it at another time, the layer itself is
  dragged: a new keyframe);
- **Ctrl + drag a square** pulls out two **handles**: the path becomes an **arc** (a bouncing ball, a jumping
  letter); it is travelled at a steady speed;
- **drag a handle** to curve the path (both handles stay aligned; hold **Alt** while dragging to set them apart:
  a sharp corner, like a bounce);
- **double-click a square**: back to a straight line.

**Orient along the motion path** checkbox (PROPERTIES, layer box): the layer turns in the direction of its movement
(car, arrow, plane); its own rotation is added.

## Animating: keyframes

A **keyframe** remembers a value at a moment; between two keyframes, Pixane Motion computes the movement.

1. Put the playhead at the start (click on the time ruler).
2. In PROPERTIES, click the **stopwatch** of a value (position, scale, rotation, opacity, size…): a first keyframe
   is set.
3. Move the playhead forward, then change the value (in PROPERTIES or with the mouse in the viewer): a second
   keyframe is set automatically.
4. **Space** plays the animation.

- **Animation > Record a movement with the mouse**: press on a layer in the picture and move; time runs while you
  move and the position follows your hand. Release to stop (a single Undo step). Useless keyframes are removed and
  the path is rounded.
- **Animation > Smooth the chosen keyframes**: softens a shaky movement (at least three diamonds chosen; do it
  again to smooth more).
- The **◆** button sets a keyframe at the current time (or removes it if there is one); **‹ ›** go to the previous
  or next one. **Animation > Keyframe here** (K) sets one on all animated values of the layer.
- Clicking the stopwatch again **stops the animation** (the value seen at that moment is kept).
- The **colour of an effect** (tint, stroke, shadow, glow…) is animated the same way: stopwatch, then another colour at
  another time. The swatch shows the colour at the current time.
- In the timeline (layer unfolded), each keyframe is a **diamond**: click to choose it (Ctrl: add more), **drag**
  to change its time, drag a rectangle to choose several, **double-click** in a row to add one, **Del** to delete
  the chosen diamonds.
- The **motion path** of the position is drawn in the viewer (dotted line, one dot per frame, one square per
  keyframe).

### Dope sheet: timing many keyframes at once

- **View > Dope sheet** (U): the timeline only shows the animated values of every layer (closed ones too). Press
  again to go back to the full view.
- On a layer's row, a **small diamond** sums up every moment where it has keyframes: a click chooses them all (Ctrl:
  add), then drag them together.
- **Alt + drag** chosen diamonds: **stretch** or **squeeze** them from the first one (the animation gets slower or
  faster). **Animation > Stretch or squeeze…** does it with an exact percentage.
- **Ctrl+C / Ctrl+V**: copies the chosen diamonds and pastes them at the **playhead** (on the chosen layer if they
  came from a single layer); with no diamond chosen, copies and pastes **layers**.
- **Animation > Time-reverse the chosen keyframes**: the movement plays backwards (speeds included); handy to make an
  exit out of an entrance.
- **Animation > Spread evenly**: spaces the chosen diamonds equally between the first and the last.
- **Alt+← / Alt+→**: previous / next keyframe (of the chosen layers, otherwise of all).

### Speed

Right-click a diamond (or **Animation > Speed of the chosen keyframes**):
- **Linear**: constant speed;
- **Easy ease** (F9): starts and arrives smoothly (the most natural);
- **Ease out (soft start)** / **Ease in (soft arrival)**: smooth on one side only;
- **Overshoot**: goes past the arrival then comes back;
- **Elastic**: moves back a little before starting, then bounces;
- **Hold**: the value stays fixed, then jumps at once to the next keyframe.

Round diamonds are "eased", square ones are "hold".

### The curve editor

**CURVES** tab, next to the TIMELINE: it shows the value chosen in the timeline (click its name or one of its
keyframes).

- **Value**: each component (x in orange, y in green…) over time. Dragging a **key** changes its time and value
  (Shift: time only, Ctrl: value only); dragging a **handle** (circle at the end of a line) changes the shape of the
  curve: sharp start and soft arrival, or the other way round.
- **Speed**: the progress from 0 to 100 % from one key to the next, the same for x and y. A handle above 100 % makes
  the value overshoot then come back (bounce).
- **Double-click**: new keyframe on the curve. **Right-click** a key: speed to the next one, delete (or the Delete
  key). **Wheel**: time zoom, **Ctrl + wheel**: value zoom, **F** or **See everything**: show all. Click elsewhere:
  moves the playhead.

## Animating text letter by letter

On a text layer, the **Animate the text** button (PROPERTIES, **Animations** card) adds an animation:

- **In** or **Out** then a preset: letter by letter fade, typewriter, rising, falling or spinning letters,
  zooming letters, cinema blur, random letters, slide from the left, word by word, line by line. The in animation
  starts at the playhead (or at the layer's start) and lasts at most 1.5 s; the out animation ends at the layer's
  end. Move or change its keyframes afterwards like any other;
- **Empty animation**: to set up yourself.

Each animation has a **selection**: **Start**, **End** and **Offset** (in % of the letters, words or lines, **By**
choice). The **Position**, **Scale**, **Rotation**, **Opacity**, **Blur**, **Colour** (and its strength) values
apply fully to the selected units, around their centre. The selection **shape**: sharp (half on the edges), ramp up
or down (units go one after another, overlapping), triangle, rounded, **wave** (repeated over the whole text: the gap
between Start and End gives the wave length; animate the **Offset** to make it run). **Order**: from the start, from the end,
from the middle outwards, random (with a **draw** to change). **Smooth movement** eases the start and end of each
letter; **Whole units** takes a letter entirely or not at all. Several animations add up.

**Ease, full effect** and **Ease, normal text** (from -100 to 100 %, can be animated) set the momentum of each letter, word
or line: 100 = very smooth, 0 = steady, -100 = brisk. “Full effect” is the side where the text is hidden or moved, “normal
text” the side where it is in place. For a brisk arrival that settles gently: -50 and 100. They replace **Smooth
movement** as soon as one of them is not 0. The preset **Word by word, with momentum** uses them.

**Expression** (under the check boxes): a small formula gives the share of each unit, in %: `textIndex` (its number,
1, 2…), `textTotal` (how many), `selectorValue` (the value of the shape), `time`, and everything expressions allow
(`wiggle`, `random`…). For example `50 + 50 * Math.sin(time * 4 - textIndex * 0.6)`: an endless running wave;
`textIndex % 2 ? 100 : 0`: every other letter. A wrong formula is written in red.

**Text on a path**: draw a mask on the text layer with the **pen** (G key, with the text selected; leave it open with
Enter, or close it for a circle), then choose it in PROPERTIES > **On a path**. The letters follow the path, turned
along its slope (that mask no longer cuts the text). **Position on the path** (%, animatable) slides the text along
the path; **The other way** puts it on the other side. Letter-by-letter animations, alignment and letter spacing
still apply. On an ellipse the path starts at the top: 50 % centres the text at the top.

**Fill opacity** and **Stroke opacity** set one without the other. The **Outline then fill** preset (Animate the
text menu) first shows the text as an outline only, then fills each letter one after another (the stroke is turned
on if it was not).

**Variable font** (box in PROPERTIES, under the text size): with a variable font such as **Bahnschrift** or **Segoe
UI Variable** (shipped with Windows), the **Weight** (100 thin … 900 black) and the **Letter width** animate smoothly.
A text animation can also change the **Weight** letter by letter (a wave of letters getting bolder). With an ordinary
font, the weight jumps from one step to the next.

**Reflection** effect (Add an effect > Layer styles): a flipped copy under the text, fading out (gap, opacity, fade
length, blur).

## Behaviours: moving without keyframes

**Behaviours** button (PROPERTIES, **Animations** card): the layer moves on its own, from the playhead.

| Behaviour | What it does |
|---|---|
| Oscillate | goes back and forth from left to right |
| Float | gently rises and falls, with a slight wiggle |
| Swing | swings like a pendulum |
| Beat | grows and shrinks like a heart |
| Blink | half fades out twice a second |
| Wiggle | moves a little at random |
| Shake | strong shaking (impact, earthquake) |
| Spin | spins without stopping |
| Drift | slowly slides |
| Grow | slowly grows |
| Fall | falls faster and faster |
| Throw | flies up then falls back |

Each behaviour has its own box in PROPERTIES: **amplitude** (or speed, acceleration), **frequency** (back-and-forths
per second), **shape** (smooth sine, triangle, jumping square, sawtooth), **phase**, **draw** (another wiggle),
**start**, **end** ("to the end"), **smooth arrival**, **Active**, **Remove**. It adds to the keyframes: a position
can be animated and wiggle as well.

**Modulator on a value** (same menu): oscillate, wiggle, constant speed or acceleration on **any value** of the layer,
effects and text animations included (for example make a glow's strength flicker).

## To the beat of the music

1. Choose the music layer (a sound, or a video with sound), then **Composition > Find the beat of the music**: the
   beats appear as small marks on the time ruler (longer at the start of each bar).
2. **Animation > Snap the chosen keyframes to the music's beats**: each chosen diamond moves to the nearest beat.
3. **Behaviours > Pulse to the beat of the music**: the layer grows suddenly on each beat, then comes back. Settings:
   **Amplitude**, **Fall back** (time to come back), **One beat in** (2: every other beat, 4: once per bar). The
   **To the beat of the music** modulator does the same on any value (opacity, rotation, glow…).

Everything is computed on the computer. If the music changes, run "Find the beat" again: the behaviours follow.

## Frame-by-frame drawing

**Layer > New > Drawing (frame by frame)** (Ctrl+Shift+B): while this layer is chosen, the left button **draws in the
picture** (Ctrl + click: choose or move another layer). Each stroke goes into the drawing of the playhead frame; a
drawing stays shown until the next drawing (one white mark per drawing on the timeline).

- Go forward one or two frames (Page Down) and draw the next one: this is traditional animation.
- **Onion skins**: the drawing before shows in red, the one after in green, only in the preview.
- PROPERTIES > Drawing: **colour**, **size**, **tool** (brush, eraser that erases the drawing only, clone stamp),
  edge **softness**, **Empty frame here**, **Copy the
  drawing here** (to change it a little), **Remove this drawing**. Ctrl+Z takes back the last stroke.
- The layer moves, animates and takes effects like the others (for example a glow on strokes drawn over a video).

### Paint on a video or a picture (brush, clone stamp, eraser)

To retouch a video frame by frame (hide a wire, a spot, a reflection…): choose the video or picture layer, then
PROPERTIES > **Paint** > tick **Paint on this layer**. The left button then paints directly on its picture (Ctrl +
click: choose or move the layer).

- **Tool**: **Brush** (colour), **Eraser** (makes the layer transparent under the stroke), **Clone stamp** (copies
  another part of the picture). **Softness**: sharp edge (0 %) or feathered.
- Clone stamp: **Alt + click** on the place to copy (a cross shows it), then paint where something must be hidden;
  the offset stays the same for the next strokes (it can also be set by hand). **Source: time** takes the source from
  another frame of the video, for example −0.5 s, when the object to hide was not there yet.
- Each painted frame stays until the next one, as for drawing: go forward one frame and use **Empty frame here** to
  start again from the original picture, or **Copy the drawing here** to keep the strokes and adjust them.
- The clone stamp always copies the original picture (not what is already painted).

## OpenFX effect plug-ins

Pixane Motion loads the **OpenFX plug-ins** (open standard for image effects, `*.ofx.bundle` files) installed on the
computer, in `C:\Program Files\Common Files\OFX\Plugins` and in the folders of the `OFX_PLUGIN_PATH` environment
variable. Each effect found appears in **Add an effect**, **OpenFX** family; its settings (numbers, boxes, lists,
colours) animate like the others.

- **Help > OpenFX plug-ins…** shows the folders read and the plug-ins taken (or the reason when they are not).
- Effects that change a picture ("filters") are taken, in 8 bits or floating-point colours. Generators, transitions,
  effects with several inputs or drawing in the preview are not yet.
- A plug-in that crashes is set aside: the picture stays as it is. Check the licence of each plug-in: some are paid
  or tied to one program.

## Data: text and charts from a table

Save a table as **CSV** (Excel or LibreOffice: Save as > CSV; semicolon, comma or tab, Excel accents included). The
first row gives the column names.

- **In a text**: PROPERTIES > Text > **Data (CSV)…**, then write `{column name}` in the text (or **Insert a field**).
  **Data row** chooses the row shown; animate it (1 at 0 s, 10 at 5 s): the text goes from one row to the next and
  **numbers count** (1 250 → 980, decimals and comma kept). An unknown field stays written as it is.
- **Bar chart**: Layer > New > **Bar chart (CSV data)…**, choose the column of names then the column of values (60 rows
  at most). A composition is created: one bar per row rising one after the other from the playhead time, its value
  counting above and its name below. Double-click it to change colours, sizes or timings.

## Copies: the duplicator

In PROPERTIES, **Layer** card, **Duplicate the layer** checkbox: the layer is drawn several times.

- **Layout**: **in a line** (number of copies, x and y gap from one copy to the next), **in a grid** (columns, rows,
  gap; centred on the layer), **in a circle** (number, radius, first copy's place; each copy can be turned according
  to its place).
- From one copy to the next: extra **rotation**, **scale**, **opacity** (negative: paler and paler) and **delay**: each
  copy replays the layer's animation a little later (cascade, wave, spiral).
- These values can be animated (stopwatch) and can receive a behaviour (for example make the radius oscillate).
- The layer's masks and effects apply to all the copies together.

## Layer styles

In **Add an effect > Layer styles**:

- **Contour**: a line around the shape (text, logo, cut-out image), **outside**, **centred** or **inside**, with
  thickness, colour and opacity; rounded corners.
- **Inner glow**: the colour comes in from the edges.
- **Inner shadow**: as if the shape were carved in (direction, distance, softness).
- **Bevel and emboss**: rounded edges, lit on one side and dark on the other (size, depth, light direction and
  height, light and shadow colours and strengths): metal or gold text together with a gradient.
- **Thickness (extruded relief)**: the layer gets a thickness, like letters cut out of a block (**depth**,
  **direction**, **side colour** mixed with the layer's own texture, **shadow towards the back**). Put it after the
  textures and the bevel, before the drop shadow: stone or metal text, embossed logo.
- **Gradient**: two colours, **linear**, **radial** or **conic** (full turn) on the shape; **Offset** and **Angle**
  can be animated: a scrolling or turning gradient (glowing button border).
- **Material (gold, silver, chrome…)**: the layer becomes polished metal: **gold**, **silver**, **chrome**,
  **bronze**, **copper**, **rose gold**; **relief** (bevel size), **light direction**, **highlights** and
  **reflection bands**, mix with the layer colours. Ideal for a golden title.
- **Long shadow**: a flat shadow stretching far in one **direction** ("flat" graphic style): **length**, **colour**,
  **opacity**, and **fades towards the end**.

Like all effects, they stack in order (for example Gradient, then Bevel, then Contour) and can be animated.

## Published values

A composition (a title, credits, a lower third) can show a few settings outside, to reuse it without opening it:

1. In the composition, choose a layer, **Publish a value** button: its **text**, its **colour** or any value
   (position, size, an effect's value…), then give it a name (“Title”, “Banner colour”).
   You can also publish the **font**, the **outline colour**, the **second colour** of a gradient, a layer's **picture** (a logo
   to replace: the new one takes the same place, undistorted) and each **field** of a text: with “{Title} ({Year})”, the
   title and the year are set separately; an empty year also removes the brackets. **Maximum width** (text PROPERTIES): a
   longer text is shrunk to fit.
2. Place this composition in another one: the layer shows a **Composition settings** box with these values. Each
   placed copy can have its own text and colours. **Original values** goes back to the composition's own. An
   animated value keeps its animation, simply shifted.
3. **Composition > Composition settings**: list of **published values** (double-click to rename, **Remove**), and
   **protected start** / **protected end**: if the composition is placed longer or shorter than its duration, the
   intro and the outro keep their speed, only the middle stretches.

Pixane Video reads these values too: right-click a Pixane Motion project in MEDIA.

## 3D: layers in space, camera

- Tick **3D layer** (PROPERTIES, Transform): the layer stays flat but is placed in space. **Depth (Z)** moves it away
  (positive value) or closer; **X rotation** and **Y rotation** tilt and turn it. 3D layers are drawn from the
  farthest to the nearest, whatever their order in the list.
- **Layer > New > Camera**: the composition is seen through this camera. Animate its **Position**, its **Depth**
  (moving forward or back: a tracking shot) and its rotations; **Camera zoom**: higher tightens the picture. Without a
  camera, a 3D layer at depth 0 keeps its size, like an ordinary layer.
- **Depth of field** (camera): 3D layers far from the **Focus distance** become blurred; **Blur away from the focus
  distance** sets the strength. Animate the focus distance to shift from one plane to another.
- Idea: photos at different depths and a camera moving slowly forward: a parallax effect, like a story told with
  photos. A floor (a shape laid down, X rotation 90°) can pass under the camera.
- The camera can have a **Parent** (a null object) to orbit around a point.

### Lights and shadows

**Layer > New > Light** lights the **3D layers** (2D layers do not change). As soon as there is a light, what it does
not reach turns dark: add a weak **ambient** light to open up the shadows.

- **Type**: **point** (a bulb, in every direction), **spot** (a cone toward the point of interest, adjustable edge),
  **parallel** (the sun: the same rays everywhere), **ambient** (everywhere, no shadow).
- Settings: **colour**, **intensity** (above 100 % for a strong light), **point of interest** (X, Y, Z), **cone
  angle** and **feather** (spot), **range** (distance where the light fades out; 0: any distance). Everything can be
  animated; the light also moves with its position and depth (Z), or by linking it to a parent.
- In the image, a **small sun** shows the light and a dotted line its point of interest; click beside the image (no layer selected) to hide them.
- **Shadows**: tick "Casts shadows" on the light (darkness and softness adjustable), then, on a 3D layer, **Casts a
  shadow** (in "Material"): its shape, transparency included, shades the other 3D layers behind it.
- **Material** of each 3D layer: accepts lights, casts a shadow, accepts shadows, **shininess** (highlights of the
  light toward the camera).

### 3D depth (extrusion)

A 3D layer (text, shape, picture with transparency, composition…) can get a real **thickness**: in PROPERTIES,
**3D depth (extrusion)** group, set **3D depth** (in pixels, towards the back). Its sides and back are drawn in
perspective: when the camera moves around it, or when the layer turns (X, Y rotation), you see the volume like a real
object, even from behind.

- **Sides**: *Colours of the layer's edge* (the sides take the layer's colour near its edge: multicoloured text keeps
  its colours) or *One colour* of your choice.
- With **lights**, each side is lit according to its direction (Shininess included); without lights, a studio light
  from the top left keeps them readable. The depth can be animated (letters rising out of the background).
- For a thickness look on a 2D layer, without a camera, the **Thickness (extruded depth)** effect (Layer styles) is
  simpler.

### The 3D menu

Everything for 3D is in the **3D** menu:

- **3D scene to get started**: a floor, a 3D text, a cube, a sphere, lights and a moving camera. They are ordinary layers:
  change the text, the colours, delete what you do not need;
- **Import a 3D object or scene…** (see below);
- **Add a 3D shape**: cube, sphere, cylinder, cone, pyramid, ring, capsule, floor. Its **shape** and **colour** can be changed
  in PROPERTIES, 3D object group;
- **Add 3D text**, or **Give the selected layers depth** (text, shape, logo, picture);
- **Camera move**: full orbit, swing, move closer, move back, fly over, rise, slide, orbit while moving closer. It starts at
  the playhead and turns around the selected 3D layer (otherwise the centre of the picture); choose its **duration** in the
  same menu. Two layers are added: the camera and the **camera centre**, the point it looks at; move this centre to aim at
  something else. If a camera is already filming, the new one takes over from there;
- **Ready-made lighting**: studio, sun, evening, stage spotlight; **Add a camera**, **Add a light**.

Only 3D layers follow the camera: tick **3D layer** in PROPERTIES for the others.

### 3D objects (glTF, OBJ, STL, PLY)

**File > Import** accepts 3D objects: **glTF** (`.gltf` or `.glb`, the open format offered by Blender, 3D model websites
and most 3D software), **`.obj`** (with its `.mtl` materials and its pictures, kept in the same folder), **`.stl`** (3D
printing, no colour) and **`.ply`**. The object becomes a 3D layer, "3D object":

- it fits in a square of 60 % of the composition height, in the centre; **Position**, **Scale**, **X, Y, Z
  Rotation** and **parent** place and animate it like any 3D layer; the **camera** sees it in perspective, from every
  side;
- its **colours** and **textures** (base colour) and its own light are kept; it is lit by the composition's
  **lights** (Shininess included), otherwise by a studio light;
- PROPERTIES, **3D object** group: number of triangles and materials read.

**Animated objects**: many `.glb` files contain animations (a walking character, a running animal, a turning engine). The
object moves as soon as it is imported; PROPERTIES, **3D object** group:

- **Animation**: which one of the file's animations to play, with its duration, or **(still)**;
- **Animation speed**: 100 % normal, 50 % twice as slow, negative backwards, 0 stopped;
- **Start further on**: the moment of the animation shown at the start of the layer;
- **Repeat**: the animation starts again endlessly; otherwise the object keeps its last pose.

The animation plays on the spot: to make the object move forward, animate the layer's **Position** too.

Not yet: compressed files (Draco).

### Working views and 3D handles

As soon as there is 3D, the **View** list appears below the preview (also **3D > Working view**): **Camera** (the exported
picture), **Top**, **Front**, **Left side**, **Right side**, **Back** and **Free**. A working view changes nothing in the project
or in the export: it shows the scene from elsewhere, with the cameras, what they film, and the lights. Layers that are not 3D
are hidden there.

- **wheel**: closer or further; **middle button** (or Hand tool): slide the view;
- **Free** view: dragging in an empty place, or with the **right button**, turns around the scene;
- **Whole composition** button: bring everything back into view;
- clicking a layer, a camera or a light selects it; dragging it moves it in the plane of the view (top view: right, left,
  forward, back, without changing the height).

**Handles** of the selected 3D layer, in every view: three arrows, **red X** (right), **green Y** (down), **blue Z** (away), move
along a single axis (**Shift**: in steps of 10 pixels). With the **Rotation** tool, three rings of the same colours turn it
(**Shift**: in steps of 15 degrees). The stopwatch works as usual: if the value is animated, a keyframe is set.

**Camera with a target** (3D menu, or **Aim at a point** in the camera's PROPERTIES): it keeps facing its point wherever it
goes. In a working view, the camera and the point each have their own arrows.

### Shadows, reflections and materials

**Shadows**: with a light that casts shadows (**3D > Ready-made lighting**), 3D objects and shapes cast their true shadow on
the floor, on the other 3D layers and on themselves. Darkness and softness are set in the light; **Casts a shadow** and
**Accepts shadows** in the layer, Material group.

**Environment**: **3D > Environment (reflections)** surrounds the scene with a setting that lights the objects and is
reflected in them: photo studio, sky and sun, sunset, neon lights, or your own **Panoramic picture**: a 360° `.hdr` picture
(the best, it keeps the true strength of the lights), `.jpg` or `.png`. **Environment settings…**: intensity, rotate, and
**Show behind the scene**. With lights as well, lower its intensity (50 to 70 %). The environment casts no shadow: keep a
light to set the objects on the floor.

**Material** (PROPERTIES, 3D object group): matte, satin, glossy, brushed metal, polished metal, mirror, or the one from the
file; **Metal** and **Roughness** can be set and animated. For an imported object, the file's material (metal, roughness,
small bumps) is used as soon as there is an environment.

3D objects next to each other in the timeline can cross: each one passes in front of the other in the right place. A flat
layer (text, picture) is always entirely in front of or behind an object.

### Filmed 3D scenes (Gaussian Splatting)

A **Gaussian Splatting** scene is a real place or object, filmed from all sides then turned into hundreds of thousands of
small splats of colour: you can move around it as if you were there. Pixane Motion does not build the scene from the
video (other programs and services do); it reads it, films it and animates it.

1. **File > Import**: a `.ply`, `.splat` or `.spz` file. The scene becomes a "3D object" layer; its subject fills the
   picture and the surroundings are kept. A `.ply` point cloud (scanner, photogrammetry) can be read too.
2. **X, Y, Z Rotation** turn it, **Scale** enlarges it. Some files come in lying down: set **X Rotation** to 90 or 180°.
3. To move around it, animate **Y Rotation**, or add a **camera** and animate it.
4. Blurry splats in front of the subject? **Hide in front of the camera** (3D object group) removes everything closer
   than this distance. The starting camera is at 1.39 times the composition width (2667 px at 1920).

**Appear as points** (PROPERTIES): place the playhead, then click **Appear**. The scene arrives as scattered points, which
gather and grow into the full picture in 4 seconds. **Disappear** does the opposite. The keyframes can be moved and
changed like any others:

- **Picture revealed**: 0 % = points only, 100 % = the full picture; **Direction**: from the centre outwards, from bottom
  to top, from left to right or everywhere at once; **Soft transition**: width of the area where one becomes the other;
- **Points shown** (how many), **Point size**;
- **Scatter** (how far they spread, in % of the subject size), **Movement fineness** (large waves or small swirls),
  **Movement speed** (0: still);
- **Points tint** and **Points colour**: for points of a single colour, which then take their own back.

Good to know: these files are heavy (often tens or hundreds of MB) and may hold 25 million points at most. If the preview
is slow, choose a 1/2 preview quality: above 1.5 million points, some are then left out on screen, never when exporting.
The light of the scene is the one it was filmed in: the composition's lights do not change it. Reflections that vary with
the angle are not reproduced. Version 4 `.spz` files are not read yet.

## Link diagram

**View > Link diagram** (F4): a window shows each composition as a column (the open one first, then those it
contains) and its layers as boxes, with the links: **parent** (yellow), **matte** by the layer above (green, dashes),
**nested composition** (purple, towards its column), **published value** (cyan, dots). Handy to find your way in a
big project. A click chooses the layer; double-click opens its composition. Wheel: zoom; drag: move the view. The
diagram follows every change.

## Puppet: bending a picture with pins

To move a character, an arm, a plant, a soft logo: choose the layer (image, shape, text, drawing, composition…), then
**Animation > Puppet: put and drag pins** (Ctrl+Shift+P).

- **Click** the layer to put a pin: at the joints and ends (shoulder, elbow, hand).
- **Drag** a pin: the picture bends around it while keeping its shapes (it does not stretch like rubber). Pins you
  do not drag hold their part in place.
- **Animate**: in the timeline, each pin has its stopwatch (Pin 1, 2…); move forward in time and drag again.
  Positions can also be set in PROPERTIES > Puppet (✕: remove a pin).
- Ctrl + click: choose another layer; uncheck the menu to get the usual moving back.

Tip: one pin moves everything; two pins rotate; three or more bend. For an arm, pin the shoulder, the elbow and the
hand, then drag only the hand.

**Skeleton**: **Shift + click** puts a pin attached to the previous one (a bone, white line between them); so shoulder
→ elbow → hand make a chain. Then drag the **hand**: the elbow follows by itself, the bones keep their length and the
shoulder (start of the chain) stays in place (inverse kinematics). Pins attached further (fingers) rotate with their
bone. In PROPERTIES > Puppet, **Attached to** changes or detaches a pin.

## Parent

In PROPERTIES, **Parent**: the layer follows the movement, scale and rotation of another one. Example: a moon
turning around a planet, or a **null object** that moves several layers at once. The parent's name is shown next to
the layer in the timeline (↳).

## Cut out an object from the video (AI)

**The AI in Pixane Motion works on your computer, not online in the cloud.** A paid service, computing on large servers, will often be faster: a little waiting is the trade-off Pixane offers you. In return, it is free and your videos stay with you. The more powerful your computer, above all the **graphics card**, the less you wait.

To keep a person or an object from a video without a green screen (rotoscoping):

1. Choose the video layer and put the playhead on a frame where the object is clearly visible.
2. **Animation > Cut out an object from the video (AI)…** (or the **Cut out an object…** button in PROPERTIES).
3. Draw a **box** around the object, then **Cut out**: the AI finds it in every frame of the layer; the rest becomes
   transparent. "Remove the object" does the opposite (the object disappears, the rest is kept).
4. In PROPERTIES, **Cut-out (AI)** group: **expand / shrink** the edge, **feather** it (animatable settings), invert,
   redo with another box, or remove.

The work is done by the **AI engine** that comes with Pixane Motion (Meta's SAM 2.1 model, Apache 2.0 licence, on the
graphics card when possible). The model is downloaded only once for the whole Suite, when you accept. The result is kept in the work folder: redoing the same cut-out is instant.

### Remove an object from the video (AI)

**Animation > Remove an object from the video (AI)…** (or **Remove an object…** in PROPERTIES) erases a person, a
thing or a logo: draw a box around it, leave **The object moves** ticked if it moves (the AI tracks it; otherwise the
box stays in place), then **Remove**. The background behind it is **taken from the other frames** of the video when it
shows there, otherwise **made up** from its surroundings (LaMa model, Apache 2.0 licence). **Remove** (next to Redo)
brings the object back. The AI engine comes with Pixane Motion; its models (PP-OCRv4, LaMa and SAM 2.1, 378 MB, Apache
2.0 licence) are downloaded only once, when you accept: during installation, on first use or in **Preferences > Artificial
intelligence > AI models**. They serve the whole Suite. On a very plain or regularly patterned background, small traces may remain.

**Large still object and fixed camera** (a monument, a poster): the AI notices it by itself. The hidden background is then made up
**only once** and laid over the whole shot: it does not shake, and the cars or people that were in front stay. In the sky, vapour trails and wires cut by the element are continued and move along with the real ones. If the camera moves
or the surroundings are alive (sea, foliage), the usual method is used.

If the Suite AI engine (ComfyUI, installed with Pixane Photo) has the **Wan VACE** or **Flux Fill** models, this larger AI then
**redraws the made-up background**, sharper: the engine starts by itself and the calculation takes several minutes. To do without it:
**Preferences > Artificial intelligence > Redraw the invented background in high definition**.

## Trace the outlines of a drawing, a logo, a text

**Layer > Trace outlines…** turns the edge of the chosen layer into a path you can edit with the pen:

- **Result**: a **new shape** placed exactly on the drawing (animate **Path end**: the stroke draws itself), or a
  **mask** on the layer;
- **Based on**: transparency (drawing, logo, text) or brightness (photo, drawing on a plain background), with a
  **threshold**;
- **Simplify**: larger means fewer points; small spots are left out; **Invert**: everything else.

The coloured line shows the result before you confirm.

## Track motion in the video

To put a title on a building in an aerial shot, or make an arrow follow a car:

1. Choose the **video** layer and put the playhead where tracking starts.
2. **Animation > Track motion in the video…**: put the square on a sharp, contrasted detail (a window corner, a spot,
   a letter) that stays visible to the end. **Two points** (well apart) also follow rotation and size changes (a
   camera that turns or moves closer).
3. **Tracked square size**: larger for a blurry detail; **Search area**: larger for fast movement.
4. **Apply to**:
   - **New null object**: it follows the movement; in the title, choose this null as **Parent**: the title follows it
     and keeps its place;
   - an existing layer: it receives the keyframes directly;
   - **the video itself**: **stabilisation**, the tracked point stays still (enlarge the video a little to hide the
     edges).
5. **Track**: one keyframe per frame. If tracking gets lost, the software tells you when: start again from there with
   another detail.

**Paste an image onto a screen, a sign, a wall**: import the image (or a video), choose the filmed video, **Track >
Four corners**, put the 4 squares on the corners of the screen (top left, top right, bottom right, bottom left), and
in **Apply to** choose the image. It is stretched over the whole composition, then gets the **Corner pin
(perspective)** effect, animated on the 4 tracked corners. This effect also works on its own (Add an effect >
Distortion): each corner is set in % of the picture.

## Track the video's 3D camera

To place a title **on the ground** in a drone shot, or a 3D object in a street filmed while walking: the software
recovers the motion of the camera that filmed the video, in 3D.

1. Select the **video** layer (it is tracked over its whole length in the composition).
2. **Animation > Track the video's 3D camera…**: hundreds of details are tracked from frame to frame, then the camera
   (position, rotations, field of view) and the scene points are solved in 3D. It takes from a few seconds to a few
   minutes depending on the length.
3. The software adds:
   - a **Tracked camera**, animated frame by frame, that moves like the video's camera;
   - a **Ground (scene plane)** null, lying on the main surface (the ground, the sea, a wall);
   - **Tracked point** nulls placed on details of the scene.
4. Make your title a **3D layer** and choose the ground or a tracked point as its **Parent**: it stays stuck to the
   scene while the camera moves. With **3D depth**, the title even has a thickness.

The final message gives the **average error** (in pixels: below 1 is very good). Tips: a sharp video, with depth and
details (not a plain sky); if the camera only **rotates on the spot** (pan), only its rotations are recovered and the
points are placed at the same distance.

## Ready-made animations

**Animation > Ready-made animations** animates the selected layers (text, shape, image, video…) in one click:

- **Entrances**, at the layer start: fade in, slide in from the left / right / top / bottom, grow, pop in with a
  bounce, spin in, drop from the top and bounce, come from afar;
- **Exits**, at the layer end: fade out, slide out to an edge, shrink, leave with a wind-up, spin out, drop, rush at
  the screen;
- **Accents**, at the playhead: pulse, shake, jump, sway, blink.

The **Duration** (0.3 to 3 seconds) is chosen in the same menu and remembered. The animation sets **ordinary
keyframes** (position, scale, rotation, opacity): you find them in the timeline to move them or change their speed.
Keys already there during the animation are replaced, the others are kept. For texts, letter-by-letter animations
stay in PROPERTIES > Text animation.

## Gallery of effects and presets

**Animation > Effects and presets (gallery)…** (**Ctrl+G**, or the **Gallery…** button next to *Add an effect*) shows
every effect and 75 presets as **animated thumbnails**, sorted by family on the left. The search looks everywhere, with
or without accents. Double-click or **Apply**:

- **Entrances**, **Exits**: at the start or the end of the chosen layers;
- **Transitions**: put the playhead on the cut between two shots; an effects layer is created above, centred on it;
- **Color moods**: on the chosen layers; if none is chosen, an effects layer colours the whole composition;
- **Title styles**: on a text, a logo or a shape;
- **Animated backgrounds**: a new layer, at the very bottom.

They are only ordinary effects and keyframes: everything can then be changed in PROPERTIES, and undone with one Ctrl+Z.

- **Add to favorites**: found again in the *Favorites* family.
- **Keep the effects of the chosen layer…** (also in the Animation menu): your settings and their keyframes become a
  preset, in *My presets*. One `.pixpre` file per preset: it can be copied to another computer (`prereglages` folder,
  next to the automatic backups).

## Markers and work area

**Markers** are named marks in time (a verse, a chorus, a cut, a drum hit):

- **M** (Composition > Add a composition marker): a flag on the timeline ruler, at the playhead; **Shift+M**: a marker
  on the **selected layer** (small triangle under its bar, it follows the layer when you move it);
- **double-click** a marker (or M where there already is one): its **name**, its **duration** (0: a simple mark;
  more: a range, drawn in colour) and its **colour**; right-click: edit or delete;
- dragging a marker's flag moves it; **Ctrl+Alt+← / →**: previous / next marker (those of the composition and of the
  selected layers).

The **work area** limits playback and export to a part of the composition: **B** sets its start at the playhead,
**N** its end (or right-click the ruler). It is drawn as a band at the bottom of the ruler (drag its edges with the
mouse); the rest of the timeline is dimmed. **Playback** loops inside the area, and **export** offers "Work area"
(selected by default). **Composition > Work area: whole composition** removes it; **Trim the composition to the work
area** cuts what is before and after (layers, keyframes and markers are moved forward accordingly).

### Rendering the preview ahead

Does a heavy composition skip frames during playback? **Composition > Render the preview ahead** (**Shift+Space**, or the lightning
button below the picture) renders every frame of the work area, then **Space** plays them smoothly.

- The **green bar** at the bottom of the ruler shows the frames that are ready. You can keep working during the rendering.
- **Shift+Space** again stops it: the ready frames are kept, and the rendering resumes where it was next time.
- **By itself**: by default, the work area renders as soon as you pause, starting at the playhead. It stops when you go back to
  work, during playback, during an export and on a laptop's battery. **Composition > Always render the preview ahead** turns it
  off or on.
- After a change, only the frames it affects are rendered again; undo it and the earlier frames come back. A layer present
  everywhere (background, camera, light) or an expression means everything is rendered again. Moving the playhead, choosing a
  layer or changing the work area does not clear it.
- It is kept in memory: when memory is almost full, the rendering stops and says so. Choose a lower **preview quality** (Half takes
  four times less room) or a shorter area. **Clear the rendered preview** frees the memory.

Composition markers are kept in the **Lottie** export (a web page can play only one part).

## Expressions

An **expression** is a small formula that computes a value at every frame, instead of keyframes (or on top of them).
In PROPERTIES, the **=** button next to every animatable value opens a menu:

- **Examples**: wiggle, loop the animation, back and forth, keep going, bounce at every key, spin forever, blink, beat
  like a heart, follow another layer with a delay, random value every second…;
- **Link to another value**: pick a layer then one of its values (position, rotation, an effect setting…): this value
  follows it;
- **Write an expression…**: the window shows right away the **resulting value** at the displayed time, or the
  **error**;
- **Remove the expression**.

The **=** button stays pressed while an expression is set (the formula appears in its tooltip).

Formulas are written in **JavaScript**. Known names:

| Name | Use |
|---|---|
| `time` (`temps`) | time in seconds |
| `value` (`valeur`) | the value without the expression (keyframes included) |
| `wiggle(frequency, size)` (`trembler`) | smooth wiggle around the value (always the same) |
| `loopOut("cycle")` (`boucle`) | repeats the keyframes; also `"pingpong"`, `"offset"` (moving on), `"continue"`; `loopIn` before the 1st key |
| `rebond(amplitude, frequency, damping)` | bounce after every keyframe |
| `linear(t, t0, t1, v0, v1)`, `ease(…)` | go from v0 to v1 between t0 and t1, straight or smoothly |
| `random(a, b)`, `seedRandom(n)` | repeatable randomness; `noise(x)`: smooth noise |
| `comp.calque("Name")` or `comp.calque(1)` | another layer: `.position`, `.rotation`, `.echelle` (scale), `.opacite` (opacity), `.valeur("effet0/force")`, `.visible` (true or false), `.valueAtTime("position", time - 0.3)` |
| `add`, `sub`, `mul`, `div`, `length`, `clamp` | maths on values with several numbers |

A two-number value (position, scale) is written `[x, y]`, for example `[value[0], 540 + Math.sin(time * 3) * 50]`.
Values read from other layers are read **without their own expression**. If a formula is wrong, the value keeps its
keyframes. Expressions are not carried into the **Lottie** export (a warning says so).

## Pen: free paths and masks

**Animation > Pen: free paths and masks** (**G** key) draws Bézier paths in the picture:

- **click**: a point (sharp corner); **click and drag**: a smooth point, the curve follows the mouse;
- **click the first point**: the path closes; **Enter** (or Esc): it stays open (a line);
- with no layer chosen, the pen creates a "Free path" **shape** (filled, with an outline); if a free shape is chosen,
  a new click elsewhere adds **one more path** to the same shape; on another chosen layer (video, picture, text…),
  the pen draws a **mask** of that layer. The whole layer stays visible while you place the points; the mask cuts it
  when the path closes.

To edit: **click a point** and drag it; its **handles** appear (drag them to bend; **Alt** to make them independent);
**Alt + click** on a point makes it smooth or a sharp corner; **click on the path**: one more point; **Delete**:
removes the chosen point. Ctrl + click chooses another layer as usual.

The **Path** can be animated like any other value (stopwatch in PROPERTIES or the timeline): move the points at another
moment and the shape or mask changes smoothly from one to the other (same number of points in each key: a point added
or removed is added or removed in every key).

A shape (rectangle, ellipse, polygon, star) becomes a **Free path (pen)** in PROPERTIES > Type: it keeps its drawing and
can be edited point by point.

**Shape modifiers** (PROPERTIES, shape group, all animatable): **Rounded corners**, **Zig zag** (size, number of
ridges, sharp or as waves), **Twist** (stronger in the centre), **Bloat / pucker**; for a free shape with several
paths, **Merge paths**: union, subtract, intersect, exclusion. To repeat a shape, the **duplicator** (Copies) works as
a repeater.

## Masks and mattes

- **Add a mask** (rectangle or ellipse) in PROPERTIES, or draw it with the **pen** (see above): only the part inside the mask stays visible. Settings:
  **Invert**, **Feather** (soft edge), **Opacity**, **Expand** (or shrink), and for several masks **Add / Subtract /
  Intersect**. These values can be animated too.
- **Matte**: the layer is only visible through the layer **just above** it, which is then hidden. *Alpha*: through
  its opaque parts (a video visible only inside the letters of a text); *Luma*: through its bright parts; the
  *inverted* versions do the opposite.

## Blend, effects, motion blur

- **Blend**: how the layer mixes with what is below: Multiply (darkens), Screen (lightens), Overlay, Add (lights),
  Difference, Lighten, Darken, Soft light.
- **Add an effect** (PROPERTIES): Gaussian blur, directional blur, drop shadow, glow, brightness and contrast, tint,
  fill with a colour, invert colours, black and white, mosaic, vignette, grain. Every setting can be animated.
  Effects apply in order (▲ ▼ to change it); **On** turns one off without losing it.
- 31 more effects, to see in the **gallery** (Ctrl+G):
  - **Blur and sharpen**: Sharpness, Lens blur (light spots), Diorama (miniature effect);
  - **Stylize**: Old film, Video tape, CRT screen, Hologram, Watercolor, Pencil drawing, Comic book, Picture outlines
    (line drawing), Emboss (raised picture), LED screen; **Scribble**: the edge of the layer, its inside hatched, or
    both, in moving hand-drawn strokes (messiness, number of passes, rate); animate **Path end** from 0 to 100 %: the
    drawing draws itself;
    **Folded and crumpled paper**: the picture looks printed on a sheet: **upright** and **flat folds**, creases, ink worn
    on the edges, picture broken by the folds, colour of the paper. With 4 to 8 **changes per second**, the sheet changes
    each time, as in a film made photo by photo. Put it on an effects layer, above a light background;
    **Glow of bright areas**: whatever is bright in the picture shines around itself (neons, white lines, reflections,
    headlights…): radius, intensity, **threshold** (0%: everything glows; 90%: only near white), with the colours of the
    picture or the chosen colour. Put it on a layer, or on an effects layer for the whole picture;
  - **Colours**: Posterize (few colors), Keep a single color;
  - **Generate**: Characters (picture in letters, code rain), Liquid metal, Star field, Northern lights, Flowing
    colors (background), **Light leaks** (warm light coming in from the edges, as in an old camera; on an effects
    layer, it lights the whole video);
  - **Distortion**: Glass (frosted, fluted, blocks), Water surface, Shock wave;
  - **Transitions**: Wipe (blinds, iris, clock…), Sliding slices.
- Effects for textures and transformations:
  - **Fractal noise** (soft, turbulent, ridges): clouds, smoke, mist, textures. **Evolution** makes it move in place
    (animate it), **Scroll** makes it slide; **Transparency** mode for smoke or mist, **Blend** mode to dirty or wear
    an image;
  - **Turbulence**, **Waves**, **Twirl**: distort the layer (water, heat, swirl);
  - **Radial blur (zoom)** and **Spin blur** around a centre: a feeling of speed, of fast rotation;
  - **Eaten edges, burn**: animate **Progress** from 0 to 100 %: the layer is eaten away and disappears, with a
    burnt edge in the chosen colour (width 0: no burn);
  - **Echo (trails)**: the layer leaves paler and paler copies where it went;
  - **Cells**: cracks, stones or bubbles; **Evolution** makes the pattern move, **Blend** mode for a cracked wall,
    **Transparency** mode to cut the layer into pieces;
  - **Shatter (cracks and pieces)**: at the **impact time**, cracks start from the **impact point** and spread during
    the **cracking time**, then the layer breaks into pieces (smaller near the impact) that fly off, spin, **tumble**
    in depth, fall (**gravity**; negative: they rise) and **fade out**. Set the number of pieces, the force, the crack
    colour and thickness; **Variant** gives another break pattern. Placed after Thickness or Drop shadow, the pieces
    keep them;
  - **Levels**, **Curves** (shadows, midtones, highlights), **Threshold** (sharp black and white, with softness): to
    adjust an image, or to make a sharp matte from a noise (put Threshold after Fractal noise);
  - **Temperature**: a warmer (orange) or cooler (blue) image, and a green / magenta tint;
  - **Light rays**: the bright parts stretch out from a centre (on an adjustment layer above a text: rays coming
    out behind the letters);
  - **Chromatic aberration**: red and blue shifted towards the edges, like a cheap lens or a glitch;
  - **Cinema grade (warm)**: orange highlights, teal shadows, S-curve contrast; **Amount** to dose it (on an
    adjustment layer, it colours the whole video).
  - **Transform**: zoom, rotation, skew and offset of the picture, with its own **motion blur** (shutter in degrees: 180 like a
    camera, 360 and more for a strong effect). On an effects layer, it moves everything below: a zoom hit on a cut, for
    instance;
  - **Shake**: the camera shakes (amplitude, shakes per second, rotation, zoom), with motion blur; animate the amplitude
    from 60 to 0 for a hit that settles down;
  - **Tiles**: the picture repeated, every other tile mirrored if you like;
  - **Edges** (Transform, Shake, Turbulence, Waves): what appears when the picture is moved: nothing (empty), the picture
    **mirrored** (the most discreet), repeated, or the last pixel stretched;
  - **Exposure**: like a camera stop, +1 doubles the light; animated from 4 to 0, a flash;
  - **Sphere, magnifier** (bulges the centre; negative strength: pinches it; mirrored **Edges**: no gap on the sides), **Mirror** (one half copied as a
    reflection of the other, line turned by the angle), **Kaleidoscope** (mirrored parts around a centre; animate the
    rotation);
  - **Reflection in water**: below the **waterline** (in % of the height), the picture above is reflected in moving water, calm
    far away and rougher in front. Put it on an effects layer, above a city, a logo, a title. Set the **wave size**, the
    **distortion**, the light reflections, the water colour and the **speed** (0: still water);
  - **Cylinder, text ring**: the drawing of the layer (a text, a logo, a picture) is repeated and wrapped around a cylinder in
    perspective. Animate **Rotation** from 0 to 360 for a full turn. **Number of copies** and **Spacing** set the size of the
    ring (letters are never distorted), **Tilt** shows it from above (negative) or from below. To make it turn **around an
    object**: two copies of the layer, "Back only" under the object, "Front only" above it;
  - **Displacement map (by another layer)**: another layer of the composition (its **number** in the list, 1 at the
    top; hide it with the eye) pushes the pixels: where it is light they move one way, dark the other way, mid grey
    they stay; channel of your choice (brightness, red, green, blue, transparency) for each direction. With an
    animated Fractal noise as the map: water, heat, frosted glass;
  - **Choke / spread the edges**: trims or thickens the edge of a cut-out layer, with softness;
  - **Generate** family: **Checkerboard** and **Sunburst (background)** fill the layer (a solid colour layer serves as
    background; animate the rays' rotation); **Circle, ring** and **Grid** are drawn on top; **Lightning** between a
    start and an end point, with branches, zigzags, glow, changing by itself several times per second; **Lens
    flare**: halo, streak and coloured reflections towards the centre of the picture (animate the source to follow a
    light);
  - **Glitch (damaged picture)**: sliding bands and split colours, changing several times per second; **Neon**: the
    outline becomes a glowing tube (flicker possible); **Halftone**: printing dots, in colour or black on white; **Oil
    painting**: brush strokes; **Strobe**: the layer turns white, disappears or inverts in regular flashes.
  Change the **Variant** for another noise pattern.
- **Motion blur**: a fast-moving layer becomes blurred in the direction of movement, as if filmed.
- **Animated number (counter)** (texts): the **#** sign in the text becomes a number that you animate: "Only # days left", "# %".
  Without #, the whole text is the number. **Format**: number, minutes : seconds, or hours : minutes : seconds. **Rounding** up for
  a countdown, down for a stopwatch. **Minimum digits**: 2 gives 05. **Decimals**: 0 to 6.
- **Dashes** (outline of a shape): **length** of each dash (0: solid line), **gap** between two dashes, **offset** (animate it: the
  dashes move along). On a circle or a rectangle they are adjusted to fit exactly. **Round ends**: with a length equal to the
  thickness, they are dots.
- **Trim start / Trim end** (shapes): animate them from 0 to 100 % so that a stroke **draws itself**.
  **Trim offset**: the drawn part slides along the shape and goes round (animate from 0 to 100 %: a line running
  around a button).
- **Fill / stroke gradient** (shapes): linear, radial or **conic** towards a second colour, or **rainbow** (every
  hue in one turn); **Gradient angle** can be animated (a turning gradient + the Glow effect = glowing border). In the
  **Glow** effect, **Glow colours > Layer colours**: the glow keeps the layer's own colours (a rainbow border glows
  in rainbow colours) instead of a single colour.
- **Second stroke** (shapes): one more border around the stroke, with its colour and thickness.

## Exporting

**File > Export…** (Ctrl+M): choose a **preset** (YouTube, social media, family, to place over a video with transparency,
website, GIF, maximum quality) or set the **format**, the **size** (same as the composition, 4K, 2K, Full HD, HD, 480p, or a
percentage from 5 to 400 %), the **quality**, **keep transparency** and **export sound** yourself. **Save…** keeps your
settings as a preset, under your own name. Also choose the **file** and the **duration** (the whole composition or a part).
The **summary** gives the duration, the number of frames and, based on your previous exports, the file size and the
rendering time; it warns about a file that already exists. The **Add to the export queue** button
puts the export in the queue; it runs when you click **Start**. The work is done in the background: you can keep working
and add other exports, which run one after another.

The **EXPORT QUEUE** panel (a tab next to PROPERTIES) shows one line per file, with its color: gray waiting, accent color
running, green finished, red failed (with the reason). A running export shows its **bar**, the percentage, the current
frame, the elapsed time and the time left; a finished one, its rendering time and the file size. Buttons on a line:

- **pause / resume**: rendering stops where it is and resumes at the same point;
- **Redo**: the same export, with the project as it was when it was added;
- **Edit**: name, format, quality… (the running one starts over);
- **folder**: shows the file in File Explorer;
- **square** (stop, the partial file is deleted) or **cross** (remove from the list).

At the top: **Start / Pause all**, **Stop** (the queue waits for “Start” again), **save the queue** to a .pixmotfile file
and **open** it again. At the bottom: **Shut down the computer when done** (one minute to cancel). After a power cut, or if
you quit and choose to finish them later, unfinished exports are offered at the next start.

The formats, grouped by family:

| Family | Formats |
|---|---|
| Share | MP4 in H.264, H.265 (also 10-bit) or AV1; MOV and MKV in H.264 / H.265; MPEG-TS. Computed by the graphics card (NVIDIA, AMD or Intel) when possible, otherwise by the processor. |
| Web (transparency possible) | WebM VP9 and VP8 **with transparency**, WebM AV1 |
| Editing (maximum quality) | ProRes 422 Proxy, LT, 422, HQ; **ProRes 4444 and 4444 XQ with transparency**; DNxHR LB, SQ, HQ, HQX, 444 (MOV or MXF); CineForm, QuickTime Animation and MOV PNG with transparency |
| Lossless (archiving) | FFV1, Ut Video, MagicYUV, HuffYUV, uncompressed AVI (with transparency), uncompressed 10-bit MOV |
| Older formats | MPEG-2 (DVD), AVI MPEG-4 (Xvid), AVI Motion JPEG, WMV |
| Web animation | GIF, animated PNG (APNG), animated WebP (with transparency), animated AVIF |
| Image sequence | PNG (8 or 16-bit), JPEG, TIFF (8 or 16-bit, LZW), OpenEXR (16-bit "half" or 32-bit, linear colours, ZIP), DPX, TGA, BMP, WebP, QOI, JPEG 2000 |
| Sound only | WAV (16, 24 or 32-bit float), AIFF, FLAC, Apple Lossless, MP3, AAC (M4A), Opus, AC-3, WMA |

Videos carry the composition's sound (AAC for MP4, Opus for WebM, lossless sound for ProRes, DNxHR and lossless formats…). Web animations and image sequences have no sound.

To place an animation over a video in Pixane Video or another editing program, choose a format **with transparency**:
ProRes 4444 (the most common), QuickTime Animation, WebM VP9 or a PNG sequence. Without transparency, the empty
background becomes black.

**File > Export the displayed frame…** (Ctrl+Alt+S) saves the frame at the current time, full size, as PNG (with
transparency), JPEG, TIFF, WebP or BMP.

### Lottie (websites and apps)

**File > Export as Lottie (websites, apps)…**: a light **.json** file, played by websites (lottie-web), Android and
iOS apps and many programs; the animation stays sharp at every size. Exported: solid colours, images (embedded in the
file), shapes (with outline, gradients, stroke that draws itself), texts (turned into outlines: the font is not
needed), drawings, null objects, nested compositions; position, anchor, scale, rotation, opacity with their
keyframes, speeds and curved paths; parents, mattes, blending modes, masks. Behaviours are computed frame by frame.
What Lottie cannot do (effects, videos, sounds, 3D, motion blur…) is listed at the end of the export.

### Command-line render (no window)

To automate (scripts, batch renders, rendering on another computer), the program **pixane-motion-export.exe**,
installed next to Pixane Motion, renders a project without opening a window:

```
pixane-motion-export "My project.pixmot" -o "C:\Renders\film.mp4"
pixane-motion-export "My project.pixmot" -o render.mov -f mov_prores_4444 -c "Credits" --end 10
pixane-motion-export "Lower third.pixmot" -o name.mp4 --value "Name=Alice Martin" --value "Colour=#c0392b"
pixane-motion-export "Lower third.pixmot" -o "C:\Renders\lower.mov" --csv guests.csv
```

- The **format follows the extension** (.mp4 = H.264, .png / .exr / .tif = image sequence, .gif, .webm, .wav…);
  `--format` picks an exact one (`--formats` lists them all).
- `--value "Name=value"` changes a **published value** (text, colour `#rrggbb`, numbers `960,540`);
  `--compositions` lists the project's compositions and their published values.
- `--csv file.csv` makes **one render per row**: one column per published value (same name), and a `file` column
  for the name of each render (otherwise: name_001, name_002…).
- Other options: `--start`, `--end`, `--duration`, `--scale`, `--quality`, `--no-audio`, `--opaque`, `--quiet`;
  `--help` explains them all. The same options exist in French (`--sortie`, `--valeur`, `--tableau`…).
- Exit code: 0 success, 1 render failed, 2 error in the command.

## Shortcuts

| Key | Action |
|---|---|
| F1 | Shortcuts (this table) |
| Ctrl+, | Preferences |
| Space | Play / pause |
| Page Up / Page Down | Previous / next frame (Shift: 10 frames) |
| Home / End | Start / end of the composition |
| K | Keyframe here |
| F9 | Easy ease on the chosen keyframes |
| Ctrl+Alt+A | Select all keyframes of the selected layers |
| U | Dope sheet (animated properties only) |
| Alt+← / Alt+→ | Previous / next keyframe |
| M, Shift+M | Composition marker, marker on the selected layer |
| Ctrl+Alt+← / Ctrl+Alt+→ | Previous / next marker |
| Shift+Space | Render the preview of the work area ahead (or stop it) |
| B, N | Work area start, end at the playhead |
| Alt + drag diamonds | Stretch / squeeze keyframes |
| Ctrl+C, Ctrl+V | Copy, paste (keyframes at the playhead, or layers) |
| Ctrl+T, Ctrl+Shift+F | New text, new shape |
| Ctrl+Shift+B | New drawing layer |
| G | Pen (free paths and masks); Enter: leave the path open; Delete: remove the point |
| Ctrl+Shift+P | Puppet (pins) |
| F4 | Link diagram |
| Ctrl+D, Ctrl+Shift+D, Del | Duplicate, split layer, delete |
| Ctrl+Shift+C | Precompose |
| Ctrl+N, Ctrl+W | New project, close project |
| Ctrl+Shift+N, Ctrl+K | New composition, composition settings |
| F2 | Rename (layer, or item of PROJECT) |
| V, H, Z, W, Y | Select, hand, zoom, rotation, anchor point (image) |
| Q, Shift+Q | Rectangle, ellipse: mask of the selected layer, otherwise a new shape |
| Shift + wheel (drawing layer) | Brush size |
| Ctrl+← / Ctrl+→ | Previous / next frame |
| Ctrl+A | Select all layers |
| Ctrl+X, Ctrl+Shift+V | Cut; paste the layers at the playhead |
| P, S, R, T, A | Timeline: only position, scale, rotation, opacity, anchor point |
| Ctrl+Alt+Home | Anchor point in the middle of the layer |
| Shift + drag the playhead | Snap to keyframes |
| I, O | Start, end of the selected layer |
| Shift+I, Shift+O | Start, end the layer at the playhead |
| Ctrl+Shift+I, Ctrl+Shift+O | Bring the layer start, end to the playhead (it moves) |
| Ctrl+Shift+E | Exact center of the composition |
| Ctrl+G | Gallery of effects and presets |
| Arrows, Shift+arrows (image) | Move by one pixel, by ten |
| Ctrl+R, Ctrl+Shift+A | Rulers and guides, snapping |
| Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z | Undo, redo |
| Ctrl+M, Ctrl+Alt+S | Export, export the displayed frame |
| Ctrl+0, Ctrl+1 | Whole composition, actual size |
| Ctrl+wheel (timeline), Shift+Z | Time zoom where the mouse is, see everything |
| F, Delete (CURVES) | See everything, delete the chosen key |
