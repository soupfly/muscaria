# Muscaria — Roadmap

A touch-first painting app for Android phones and tablets, built on Krita's painting
engine, with an interface and workflow in the style of ibis Paint X.

**Ground rules**
- Same workflow and layout ideas; no ibis Paint name, icons, brushes, materials or art.
  Every brush, material and icon is made by us or comes under a free licence (CC0 / OFL).
- Krita is GPL-3, so this fork is GPL-3 too. The source must be public once we give the APK
  to anyone else.
- No ads, accounts or cloud services.
- Low memory first: the test phone has 3.6 GB RAM, the laptop 3.5 GB. Heavy builds run on
  the Steam Deck (8 cores, 14 GB RAM, podman) or on GitHub Actions.

**Test devices**
- Galaxy A15 (DoorCam phone): Android 16 (SDK 36), arm64-v8a, 1080×2340, about 1 GB free
  RAM while DoorCam runs. DoorCam may be stopped while testing.
- Tablet: not chosen yet. Until there is one, an Android tablet emulator on the Steam Deck
  stands in (see "Tablet emulator on the Steam Deck" below). The layout must also work at
  1200×1920 and larger.

---

## Features and whether they're doable

Status key:
- **Built in**: Krita already has it; we only need a touch-friendly control.
- **Adapt**: Krita has the engine part; it needs real UI or code work.
- **New**: Krita has nothing like it; we write it.
- **Not planned**: out of scope, with the reason.

### Interface and workflow
| Feature | Status | Notes |
|---|---|---|
| Bottom toolbar (tool, brush, colour, undo, redo, layers, menu) | New | The core of the project: a new touch main screen in place of Krita's desktop window |
| Side sliders for brush size and opacity | New | Part of the touch shell |
| Pinch zoom, rotate, pan | Built in | Krita's canvas input already handles it |
| Two-finger tap undo, three-finger tap redo | Built in | Krita's touch shortcuts; set as defaults |
| Long-press eyedropper | Adapt | Krita has a colour sampler; wire it to long press |
| Stylus-only drawing (palm rejection) | Built in | Krita setting "touch painting off"; expose as a toggle |
| Home gallery of artworks with thumbnails | New | Krita opens files; we add a gallery screen over the app's folder |
| New-canvas sizes (screen, A4, square, custom, DPI) | Adapt | Krita templates + a touch dialog |
| Phone and tablet layouts | New | One shell, two breakpoints |
| Fullscreen / hide UI | Built in | Canvas-only mode |
| Reference window (floating photo) | Adapt | Krita reference images; needs a floating touch panel |
| Gallery folders, reordering, trash for deleted artworks | New | Local only, in the gallery screen |
| Grid and comic print guides (bleed, trim) on the canvas | Adapt | Krita grid and guides; touch settings needed |
| Stylus hover crosshair, palm-rejection settings | Adapt | Krita pen settings; touch panel needed |

### Brushes
| Feature | Status | Notes |
|---|---|---|
| Brush library (pens, pencils, airbrush, markers, watercolour, blur, smudge, effects) | Adapt | Krita's engines can do all of these; we make our own preset set (target ~100 at first, more later) |
| Touch brush picker with stroke previews | New | Krita's preset chooser is desktop-sized |
| Stabilizer (strength slider) | Built in | Krita's stabilizer / weighted smoothing |
| Start and end taper (force fade) | Built in | Krita's fade and pressure sensors |
| Simplified brush settings (size, opacity, spacing, hardness, taper) | Adapt | Map a few Krita settings to a small panel; keep "advanced" hidden |
| Custom brush from an image | Adapt | Krita's brush tip from image; touch UI needed |
| Favourite brushes | Adapt | Krita tags |
| Pattern brushes (chains, lace, grass, sparkles, stamps) | Adapt | Krita brush tips (mono and colour) with spacing, rotation and scatter; our own art |
| Two-colour outline brush (body + outline in one stroke) | New | No ready-made Krita equivalent; see phase 7 |
| Brushes shared online | Not planned | Import and export of bundles instead |

### Tools
| Feature | Status | Notes |
|---|---|---|
| Brush, eraser, smudge, blur | Built in | Eraser as a mode on any brush, as in ibis |
| Fill bucket with gap closing | Done | Fill panel with close gaps, expansion, line-art reference, swipe to fill, lasso fill and erasers (8c) |
| Lasso fill | Built in | Lasso selection, then Fill in the selection bar |
| Gradient | Built in | Touch control for the stops |
| Selection: rectangle, lasso, magic wand, select by colour | Built in | Touch selection bar (invert, clear, fill, cut, copy) is new |
| Move / transform / free transform / perspective / mesh | Built in | Touch handles need checking |
| Liquify | Built in | Krita transform tool's liquify mode |
| Text tool with fonts | Adapt | Krita's text tool is weak on touch; bundle OFL fonts; on-screen keyboard testing needed. One of the harder items |
| Shapes (line, rectangle, ellipse, polygon) | Built in | Krita's tools paint at once; ibis-style live shapes are phase 9 |
| Rulers: straight, circle, ellipse, radial, perspective | Adapt | Krita painting assistants; ibis-style quick ruler buttons are new |
| Symmetry rulers (mirror, kaleidoscope, rotation) | Built in | Krita multibrush / mirror tools |
| Frame divider (comic panels) | New | Krita's comics manager is a Python plugin, not on Android; write a panel tool in C++ |
| Canvas flip and rotate | Built in | |
| Speech bubbles, arrows, rounded rectangle, Bézier curve, polyline | Done | Shapes panel: Krita's shape tools plus our bubbles and arrows as vector shapes (8b) |
| Array rulers (repeat a stroke in a row or in perspective) | New | Krita's multibrush copies strokes, but not in a row or in perspective |
| Surrounding fill and eraser, eraser bucket | Adapt | Krita's Enclose and Fill tool, and fill in the Erase blend mode |
| Copy pen, lasso eraser | Adapt | Krita clone brush; lasso fill in erase mode |
| Select by colour range, grow and shrink selection | Built in | Touch controls needed |
| Vector layer and vector tool | Done | Vector panel and shape bar: draw, select, drag points, width, colour (8a) |

### Layers
| Feature | Status | Notes |
|---|---|---|
| Layer list with thumbnails, add, duplicate, delete, reorder, merge | Built in | Touch layer panel is new |
| Blend modes (all common ones) | Built in | Krita has more than ibis |
| Clipping | Built in | Krita's "inherit alpha" (clipping) works the same way |
| Alpha lock | Built in | |
| Layer folders | Built in | |
| Layer opacity | Built in | |
| Import photo as layer, camera | Adapt | Android picker; Krita Android can already import |
| Adjustment layers (filters that stay editable) | Done | + › Adjustment layer… / Filter mask…, edited by tapping them again (8a) |
| Line extraction (photo/sketch to clean lines) | Adapt | Chain of Krita filters (desaturate, levels, colour-to-alpha) as one action |
| Layer limit by memory | New | Show a warning before memory runs out, not a crash |

### Filters and adjustments
| Feature | Status | Notes |
|---|---|---|
| Hue/saturation, brightness/contrast, levels, curves, colour balance, gradient map | Built in | Touch preview panel is new |
| Gaussian blur, motion blur, mosaic, sharpen, noise | Built in | |
| Glow, drop shadow, outline (stroke) | Built in | Krita layer styles |
| Halftone / screentone | Built in | Krita 5.1+ screentone fill layer and halftone filter |
| Focus lines and speed lines (manga) | New | Small generator in C++ |
| Chromatic aberration, posterize, others | Adapt / Built in | Some exist, some to write |
| Filter as a brush (paint a filter on) | Adapt | Krita filter brush engine |
| More of Krita's filters and layer styles in the panel (stroke, glow, bevel, drop shadow, pixelate, unsharp mask, distortions) | Built in | Add them to the touch filter list |
| New effect filters: god rays, glitch, retro game, chrome, bloom, cross filter, stained glass, extrude, anime/manga background, rain, QR code | New | Small generators or filter chains in C++ |

### Colour
| Feature | Status | Notes |
|---|---|---|
| Colour wheel / square, HSV and RGB sliders, hex | Built in | Touch colour panel is new |
| Recent colours | Built in | |
| Palettes (save, load) | Built in | |

### Materials, fonts, extras
| Feature | Status | Notes |
|---|---|---|
| Materials library (tones, patterns, backgrounds) | Adapt | Our own and CC0 materials as a Krita resource bundle; no ibis materials |
| Fonts library | Adapt | Bundle OFL fonts |
| Drawing-process (timelapse) video | Adapt | Krita's recorder saves frames; video export needs ffmpeg in the Android build — check in phase 1 |
| Simple animation (frames, onion skin) | Built in | Krita's timeline is fuller than ibis's; a simplified frame strip is new |
| Export PNG, transparent PNG, JPG, PSD | Built in | |
| Share to other apps (Android share sheet) | Adapt | Krita Android saves through Android's file picker; share intent is new |
| PSD import and export from the touch screens | Built in | Krita supports PSD; add it to the back menu |
| Animation video mode with audio tracks | Adapt | Krita's timeline can import audio; the strip needs it |
| Native file format | Built in | .kra (opening ibis .ipv files: not planned, closed format) |

### Not planned
| Feature | Why |
|---|---|
| Online gallery, accounts, uploading, cloud sync | Needs servers; out of scope |
| Ads, subscriptions, reward videos | Not wanted |
| ibis materials, brushes, fonts, icons | Not ours to copy |
| AI features (super-resolution, background removal, AI watercolour, AI disturbance) | Need online models; not wanted |
| 3D materials and 3D layers | Krita has no 3D engine; too big for now |
| Opening .ipv files | Closed format |

---

## Phases

### Phase 0 — Prototype (now)
A clickable touch mockup in the browser (`prototype/index.html`) that you can actually draw
on: bottom toolbar, side sliders, brush/colour/layer panels, gestures, gallery. We try it
on the A15 and settle the layout before writing C++.
**Done when:** the layout feels right on the phone, and the list of changes is written down.

### Phase 1 — Build pipeline
1. On the Steam Deck: build plain Krita for Android (arm64-v8a) with KDE's Docker route
   (podman), using the latest stable Krita branch. Write it up as a script.
2. Install it on the A15 and measure: start time, memory with a 1080×2340 canvas and 10
   layers, whether ffmpeg (timelapse) and Qt Quick are in the Android build.
3. Own package id (`com.soupfly.muscaria`) and signing key, so it installs beside the real Krita.
4. GitHub Actions workflow that builds the APK (check the 6-hour limit and disk space;
   cache the dependencies). The Deck stays as the fallback.
**Done when:** one command (Deck) and one push (GitHub) each produce an APK that runs on the phone.

**Progress (2026-12-18):** step 1 done, step 2 measured.
- `build/build-apk.sh` builds the krita/6.0 branch (Krita 6.0.5.1 is the newest stable; on
  Android it builds the Qt5 edition, which calls itself 5.3.6) in KDE's
  `krita-android-sdk36-2204` image with podman, following KDE's own `android.yml` job. The
  dependencies come prebuilt from KDE. First build: about 40 min to compile and 4 min to package.
  The APK is 184 MB (arm64-v8a, debug, package `org.krita.debug`). The 5.2 line can no longer
  be built this way: KDE removed its sdk35 image.
- On the A15: first start about 65 s (it unpacks resources), then about 16 s. 1080×2340 canvas:
  about 504 MB in use; with 10 filled layers (97 MB of image data) about 612 MB, with 655 MB
  of the phone's 3.6 GB still free. Finger drawing works.
- Qt Quick is in the build (Quick, QuickControls2, QuickWidgets, Shapes), and so are ffmpeg's
  libraries (avcodec, avformat, avfilter, swscale) and the recorder docker, so timelapse can work.
- The stock interface doesn't suit a phone: it picks a 320% scale, at which New Image is wider
  and taller than the screen and Create can't be reached; at 200% it just fits. It is the
  desktop layout (menu bar, tool box, docks). A "Support Krita" box shows on the second start.
- Step 3 done: `build/0001-muscaria-package-id-and-signing.patch` gives the package id
  `com.soupfly.muscaria` and the name "Muscaria", and signs with our own key (see
  `build/README.md`; the key is never in git). It installs and runs beside `org.krita.debug`
  on the A15. A rebuild after a small change takes about 5 minutes.
- Step 4 done: `.github/workflows/build-apk.yml` runs the same `build/build-apk.sh` with docker
  on GitHub. First run: 40 minutes, APK attached to the run; the compiler cache is kept for
  later runs (the second took 12 minutes). It signs with our key from the two repository
  secrets (see `build/README.md`), so GitHub and Deck builds update each other on the A15.
**Phase 1 is done.**

### Phase 2 — Fork and quick wins (no new UI yet)
Rebrand (name, icon, about). Phone-friendly defaults: touch gestures, stabilizer, stylus-only
toggle, canvas-only mode, larger UI scale. Our first brush preset bundle.
**Done when:** stock-looking Krita, but much nicer to draw in on the phone.

Progress (2026-12-18, tested on the Galaxy A15):
- [x] Rebrand: launcher icon, splash picture and About picture from our logo; app name
  "Muscaria" (patch 0002, pictures in `build/overlay/` made by `art/make_android_assets.py`).
  Krita's credits, links and licence stay in the About box.
- [x] No donation pop-ups: Krita's support offers buy through Google Play for Krita's own
  app, which can't work under our package name, so the splash button, the auto-shown offers
  and the start page banner are hidden (patch 0003). The "Support Krita" link stays.
- [x] Interface size: on first start it picks a size that leaves the screen's short side
  at least 540 pixels wide (2× on the A15, instead of 3.2×), without asking (patch 0004).
- [x] Touch gestures were already there: 2-finger tap undo, 3-finger redo, 4-finger
  canvas-only. Stylus-only is Settings → Configure Krita → Pen/Touch "Disable Touch on Canvas".
- [x] Our first brush bundle, "Muscaria Brushes" (13 brushes: Pencil, Soft Pencil, G-Pen,
  Fineliner, Marker, Airbrush, Watercolour, Oil Paint, Crayon, Blender, Pixel Pen, Eraser,
  Soft Eraser). Made from Krita 4's CC0 default brushes by `art/make_brushes.py`, with sizes
  for a phone canvas, our own thumbnails, and fixes for finger drawing (the Marker's width
  followed pen tilt). Brushes open on the Muscaria tag, starting with G-Pen and Eraser
  (patch 0005). All 13 were drawn with on the A15.

Phase 2 is done.

### Phase 3 — Touch shell
The new main screen from the prototype: bottom toolbar, side sliders, top bar, panel system.
Built in Qt (Qt Quick if the Android build has it, otherwise Qt Widgets), driving Krita's
existing actions and canvas. The desktop window stays available on large tablets as
"Advanced mode".
**Done when:** you can draw, change brush/size/opacity/colour, undo/redo, and save without
touching the desktop UI.

Progress (built with Qt Widgets, in `build/overlay/libs/ui/muscaria/KisTouchShell.cpp`):
- [x] Start screen with the logo: New canvas (screen-sized, no dialog), Open image, Advanced mode
- [x] Bottom bar: brush/eraser, tools panel (12 tools), brushes panel, colour, full screen,
      layers menu with the layer count, back menu
- [x] Size and opacity sliders with − and + buttons; top row: undo, redo, view menu, selection menu
- [x] Save without dialogs: a new canvas goes into the app's `artworks` folder as `.kra`
- [x] Krita's menus, toolbars and dockers stay hidden; Advanced mode brings them back, and
      a round pen button returns to touch mode
- [x] The four-finger tap hides and shows the bars (not yet tried on the phone)
- [x] Tested on the Galaxy A15: drawing, brush pick, size, opacity, colour, eraser, undo, redo,
      tools, add layer, save, full screen, advanced mode and back

Phase 3 is done. Still rough, and for phase 4: the colour button opens Krita's own colour
dialog, the layers button is a menu rather than a panel, and Save as/Export/Open still use
Krita's file dialogs.

### Phase 4 — Panels
Brush picker, colour panel, layer panel, tool list, filter list with previews, selection
bar, new-canvas dialog, home gallery.

Progress (each panel is its own file next to the shell, sharing `KisTouchWidgets.h`):
- [x] Brush picker and tool list (from phase 3: the brushes panel and the 12-tool panel)
- [x] Colour panel: hue ring with a saturation/brightness diamond, previous and new colour,
      hex field, HSB and RGB sliders, a palette tab with the 10 latest colours
- [x] Layer panel: thumbnails, tap to pick, eye, drag handle to reorder, add, duplicate,
      import, group, clear, invert, flip, merge, delete, clipping, alpha lock, blend mode,
      opacity (one undo step per drag)
- [x] Filter list with live previews, grouped into Adjust, Blur and sharpen, and Effects;
      tapping one opens Krita's filter dialog
- [x] Selection bar while something is selected: deselect, invert, fill, clear, copy, cut,
      paste, transform (Krita's own floating selection bar is off in touch mode)
- [x] New-canvas sheet: import a picture, custom size, this screen, square, 3:4, 9:16, wide,
      comic page, A4
- [x] Home gallery ("My Gallery"): thumbnails of the saved artworks, tap to open, hold for
      open, duplicate, rename, delete; "Save and go to My Gallery" in the back menu
- [x] Tested on the Galaxy A15: every item above, including layer drag-reorder, clipping,
      alpha lock, blend modes, the one-step opacity undo, and the gallery's hold options

Phase 4 is done. Still rough, for phase 6: the rename box and Krita's filter dialogs are
small desktop dialogs, Krita's autosave-recovery dialog is wider than a phone screen, and
filter previews of a nearly blank canvas are just white.

On Android this Qt holds a touch press back until the finger moves or lifts, and a long
press arrives as a right-button click, so "hold" in our panels means the right button.

### Phase 5 — Missing features
Frame divider, focus/speed lines, line extraction action, ruler quick buttons, materials
bundle, fonts, share sheet, simplified animation strip, timelapse export.

Done in three parts: 5a the drawing helpers, 5b materials, fonts and sharing, 5c animation
and timelapse.

Progress (5a in `build/overlay/libs/ui/muscaria/KisTouchGenerators.cpp`, each with a live
preview and one undo step):
- [x] Frame divider: "Frames" in the tools panel; 10 page layouts, line, gap and margin;
      adds a white frames layer on top with the panels cut out, so drawing below shows
      only inside the panels
- [x] Focus lines and speed lines: a "Comics" group at the top of the filter list; count,
      thickness, clear middle, ragged edge or angle; focus lines centre on a tap on the
      preview, or on the selection
- [x] Line extraction (same group): dark parts of the current layer become black lines on
      a new layer, and the current layer is hidden
- [x] Ruler button in the top row: straight line, parallel lines, circle or ellipse,
      circles round a centre, lines to a point, mirror left/right and top/bottom, move the
      handles, remove all; adding one turns on the brush's snapping (Krita's assistants)
- [x] Materials ("Materials" in the tools panel, `KisTouchMaterials.cpp`): 9 screen tones,
      9 patterns and 3 paper textures, all drawn by our own code, with size and angle;
      a tap fills the selection, or the whole canvas, on a new layer in the current colour
- [x] Share sheet: "Share…" in the back menu sends the whole picture as a PNG to any app,
      through our ShareProvider (`packaging/android/apk/src/org/soupfly/muscaria`, patch 0007)
- [x] Fonts and text: 8 OFL fonts from google/fonts (Comic Neue, Bangers, Patrick Hand,
      Caveat, Fredoka, Anton, Lora) with their licences, as APK assets found through
      `etc/fonts/conf.d/60-muscaria-fonts.conf`; the Text tile opens a touch panel
      (`KisTouchText.cpp`) with font tiles, size, outline and across/down, adding an
      editable Krita text shape on a vector layer, then the move tool to drag it
- [x] Animation strip (film button in the top row, `KisTouchAnimation.cpp`): a cell per
      frame of the current layer with its picture, + for a new blank frame, play and stop,
      onion skin for the layer; hold a cell to duplicate, clear or delete it, hold play
      for the speed (new animations start at 8 frames a second); "Export animation…" in
      the back menu opens Krita's render dialog
- [x] Timelapse: "Record timelapse" and "Export timelapse…" in the back menu use Krita's
      recorder; patch 0008 records into the app's own storage, so no folder picker; the
      export makes an MP4 with the phone's encoder and can remove the recordings after

### Phase 6 — Tablets, speed and release
Tablet layout, memory warnings and limits, start-up speed, a test pass on the phone and a
tablet, public GitHub repo and release APK.

- [x] Back key: Android 13+ sends Back to an OnBackInvokedCallback (`BackHandler.java`), older
      versions as a key; both go to `KisTouchShell::handleBack`. It closes a menu, a dialog,
      the panel or full screen, else opens the back menu; in the gallery it sends the app to
      the background. Back must never reach Qt unhandled: Qt then closes the main window,
      and the app ends the next time it is opened.
- [x] Tablet layout: back menu → Screen layout (Automatic, Phone, Tablet). Automatic means
      tablet when the short side is 600 or more; panels become a side sheet on the right and
      the sliders and strip keep a sensible width. Tested on the phone by forcing Tablet; no
      tablet to test on yet.
- [x] Memory: a red banner when free memory drops below about three layers of the canvas
      (checked every 4 s), and a tip when a new canvas is large for the free memory. Old
      `KritaFrameCache*` folders left behind by killed sessions are removed at start-up.
- [x] Start-up: the text properties docker (QML) took 5 of the 7 s to build the main window,
      and the touch screens never show it. Patch 0009 leaves it out while the touch shell is
      on and makes it when Advanced mode opens. Launch to a ready gallery: 11.6 s → 6.5 s on
      the A15.
- [x] Test pass on the phone: Back, tablet layout, memory banner, cache cleanup, Advanced mode.
- [x] Release APK on GitHub: v0.1.0 (pre-release), signed arm64-v8a APK from the c964b88 build.

---

### Tablet emulator on the Steam Deck
No real tablet yet, so the tablet layout (phase 6) has only been tried by forcing Tablet on
the phone. The Deck can run Google's Android emulator: its Zen 2 CPU has AMD-V, so the
emulator gets KVM, and its 16 GB of RAM leave room for a 4 GB tablet. It runs without a
window (`-no-window`) and is driven over adb from the laptop, the same way as the A15:
installs, taps and screenshots. Do this before 7h, so phases 7 and 8 are tested on a tablet
too.

- [x] T1. Check the Deck: `/dev/kvm` exists and the `deck` user can open it (else add a udev
      rule or the `kvm` group, which survives SteamOS updates only if set up again by a
      script), and there is about 15 GB free in `/home`.
      Done 2026-12-20: `/dev/kvm` is open to every user on SteamOS 3.9; 78 GB free.
- [x] T2. Install the Android command-line tools in `~/Android` on the Deck (user space,
      nothing in the read-only system): `emulator`, `platform-tools`, and an Android 16
      (API 36) x86_64 system image without Play Store, so no Google account is needed.
      Done 2026-12-20, 5.7 GB in `~/Android`: a Java 21 runtime (Temurin) in `~/Android/jre`
      for Google's tools, and in `~/Android/sdk` the command-line tools, the emulator,
      platform-tools and `system-images;android-36;google_apis_tablet;x86_64`.
- [x] T3. Make two tablet devices (AVDs):
      - 10-inch, 1200×1920 at 240 dpi (the roadmap's smallest tablet);
      - 11-inch, 2560×1600 at 320 dpi (a large tablet).
      4 GB RAM, 2 CPU cores and an 8 GB data disk each; landscape and portrait both tested.
      Both made by a script, `build/emulator/make-avds.sh`, so they can be made again.
      Done 2026-12-20: `tab10` and `tab11`.
- [x] T4. Run the APK on them:
      - our APK is arm64-v8a only; Android 11+ x86_64 images run arm64 apps through
        Google's ARM translation, so try that first;
      - if Krita is too slow or crashes under translation, add an x86_64 build to the
        Deck build script and the GitHub workflow (Krita's own Android CI builds x86_64),
        used only for the emulator and never released.
      Done 2026-12-20: the arm64 APK runs on both through Google's ARM translation
      (`libndk_translation`), so no x86_64 build is needed. It is slow: the emulator starts
      in about 55 s, installing takes about 1 minute, the app's first start takes about 5
      minutes (8 on `tab11`) and later starts about 45 s.
- [x] T5. A start and stop script, `build/emulator/tablet.sh start|stop|shot NAME`:
      starts the emulator headless (`-no-window -no-audio -gpu swiftshader_indirect`, or
      `host` if the Deck's GPU works), forwards adb to the laptop
      (through an ssh tunnel to `steamdeck.local`), and keeps the
      Deck awake while it runs. Never run it during an APK build: both together could run
      out of memory.
      Done 2026-12-20, with `tablet.sh adb ...` too. It refuses to start while a build runs,
      runs the emulator as the user service `sk-emu` under `systemd-inhibit`, and reaches
      it as `localhost:5557`. The Deck used about 6.4 GB of RAM with `tab10` running.
- [x] T6. First tablet test pass: gallery, new canvas, every panel as a side sheet, the
      brush picker (7a), the animation strip, rotate between landscape and portrait, the
      interface size picked on first start, and the Back key. Write down what the emulator
      can't show (pen pressure and hover, real speed) for when a real tablet is found.
      Done 2026-12-20 on `tab10` (portrait and landscape) and `tab11` (landscape). All
      worked:
      - the gallery and the New sheet;
      - a new canvas;
      - brushes, colour and layers as side sheets on the right;
      - the animation strip;
      - turning between portrait and landscape;
      - Back: it closes the menu, and on the canvas it opens the menu, as on the phone;
      - the first start picks Android's own scale (1.5 at 240 dpi), not a phone-sized one.
      Fixed:
      - the side sheet was 360 wide, narrower than a phone, and cut brush and layer names
        short; it is now 420–520;
      - the New and artwork sheets stretched across a big tablet; they now keep at most 640
        and sit in the middle.
      Not fixed: "This screen" always offers a portrait size (1600 × 2560 on `tab11` held
      sideways), which is on purpose.
      The emulator can't show pen pressure, tilt or hover, or real drawing speed (ARM
      translation makes it much slower than a real tablet). A small mark left where the
      finger last was is Krita's brush outline, not paint.
- [x] T7. From then on, every phase 7 and 8 test pass (7h, 8m) and the ibis comparison
      checks run on the A15 and on one tablet emulator. ibis Paint X is not installed on the
      emulator (it would need the Play Store); tablet checks compare against the phone's
      ibis and ibis's help pages.

### Phase 7 — Brushes
Comparison with ibis Paint X 14.1.8 (2026-12-19): ibis has 428 brushes in a window with a
category rail, a row per brush with a stroke preview, a big preview of the current brush, and
search. Muscaria has 13 brushes of its own plus 123 of Krita's, shown in Krita's thumbnail
grid. Krita's engines (pixel, colour smudge, bristle, particle, spray, hatching, shape, …) can
do everything ibis's four brush types do except the two-colour outline pen. Phase 7 closes the
gap. As always: our own brushes, names, tips and thumbnails, nothing taken from ibis.

- [x] 7a. Touch brush picker (`KisTouchBrushPanel.cpp`) in place of Krita's preset chooser:
      - a category rail on the left: All, Favourites, Recent, then our categories, then
        Krita's own sets;
      - a row per brush with a stroke preview drawn by the brush itself, the size, a
        favourite button and a › for its settings;
      - the current brush as a big stroke preview with its name at the top;
      - size and opacity sliders with −/+ at the bottom;
      - search with the box under the list: Android slides the app up until the box sits
        on the keyboard, so the results above it stay in sight (moving the box closes the
        keyboard, and Qt here can't tell how tall the keyboard is);
      - stroke previews rendered once and cached, so the panel opens fast.
      Done 2026-12-19. The › opens Krita's brush editor until 7b; Back closes it. Krita's
      "a) " name prefixes are hidden, and its "My Favorites" tag is left out of the rail.
      Its ibis comparison check (V7a, below) passed on 2026-12-20 after making the rows bigger.
- [x] 7b. Simple brush settings behind the › (`KisTouchBrushSettings.cpp`), on four tabs:
      - Basic: start taper, pressure → size, pressure → opacity, thinner when fast, fainter
        when fast (size and opacity stay on the panel's sliders);
      - Shape: round or square tip, hardness, roundness, angle, spacing, follow the stroke;
      - Jitter: scatter, size, opacity, angle;
      - Texture: on or off, pattern (Krita's patterns, with thumbnails), scale, strength.
      Reset, Save, Save as new (a finger-sized name box) and More… (Krita's full editor).
      Changes apply at once and the big preview redraws when a slider is let go. Back goes
      from the settings to the list, then closes the panel.
      How: Krita's option classes live in kritalibpaintop, which links to kritaui, so a small
      bridge in that library (`plugins/paintops/libpaintop/muscaria/`, patch 0012) reads and
      writes the options with them and kritaui calls it through `KisTouchBrushOptions`. A
      brush changed here opens the same in Krita's editor.
      Only the pixel and colour smudge engines get the tabs; other engines (mypaint, sketch,
      spray, …) show a notice, size, opacity and More…. Not doable in Krita's engine: an end
      taper (a stroke doesn't know where it will end); count, which only the spray engine has.
      Picking a picture tip waits for 7f. Done 2026-12-20.
- [x] 7c. Grow the library to about 100 brushes in these categories (rough targets):
      - Pencils and sketching (10): hard, soft, mechanical, coloured, charcoal, chalk;
      - Inking pens (15): nib pens with different tapers, brush pens, fineliners, a rough
        ink, a bleeding ink;
      - Markers and felt pens (8);
      - Airbrush and soft shading (8);
      - Watercolour and wet paint (12), using colour smudge so colours mix;
      - Oil, gouache and acrylic (10), using bristle and colour smudge;
      - Crayon, pastel and textured dry media (8);
      - Comic tools (10): hatching, screen-tone brushes, speed-line and flash brushes;
      - Pattern and effect brushes (12), see 7d;
      - Blur, smudge and erasers (7).
      Built by `art/make_brushes.py` from Krita's CC0 brushes and our own tips, with sizes
      for a phone canvas and fixes for finger drawing. The bundle needs a new file name so
      patch 0005 copies it into existing installs.
      Done 2026-12-20: 107 brushes in `Muscaria_Brushes_2.bundle`, from Krita 3's and 4's CC0
      bundles: pencils 10, inks 16, markers 8, airbrush 8, watercolour 12, paint 10, pastels
      8, comic 10 (hatching, three tones, a tone eraser, speed lines and a flash burst with
      our own tips, shape fill), patterns 18 (stamps, plants, hair, fur, pointillism, wood,
      scales), blur and erase 7. Each brush has the tag "Muscaria" and "Muscaria: <category>";
      the panel's rail shows the categories in that order. The 13 first brushes keep their
      names, so favourites stay. Patch 0005 removes the old bundle (from the user's folder
      and from Android's unpacked assets, which keep files an older version shipped).
      Nothing needs pen tilt. Krita 3's pastels used a pattern Krita no longer installs:
      they use Krita 4's rock texture.
- [x] 7d. Pattern and effect brushes with our own tip art: chain, lace, rope, stitches,
      grass, leaves, flowers, stars, sparkles, hearts, bubbles, snow, clouds, fur. Mono tips
      take the current colour; colour tips keep their own.
      Done 2026-12-20: 15 tips drawn by `art/make_brushes.py` (TIPS), plus the two comic
      ones from 7c. Strips (Chain, Lace, Rope, Stitches, Cross Stitch, Fur) hold one repeat
      per dab, turn with the stroke (drawing angle, no fan corners) and sit end to end
      (spacing 1). Stamps (Stars, Sparkles, Hearts, Bubbles, Snowflakes, Clouds, Flowers,
      Leaves) are scattered with a random size and angle; Grass stands upright on the
      stroke. Flowers and Leaves are colour tips (an image stamp); the rest take the current
      colour. They replace the Krita-made Sparkles, Hearts, Bubbles, Leaves, Grass, Snow and
      Fur. Patterns is split into Patterns (13) and Stamps (13): 115 brushes in all.
- [x] 7e. Two-colour outline brush, for body and outline in one stroke. Research first. One
      option is to paint onto a temporary layer with Krita's stroke layer style and merge
      down when the stroke ends; another is a small new paint-op. Pick the one that stays
      fast on the A15.
      Done 2026-12-20, as an outline mode in Krita's quick brush (roundmarker), the fastest
      round engine. Layer styles were not used: they would need a layer per stroke. Each
      dab adds to two coverage masks, the body and the body plus the outline, and the
      stroke's pixels are made from both. A stroke is painted on Krita's temporary stroke
      layer, so its crossings join and its outline covers older strokes. Files:
      `build/overlay/plugins/paintops/roundmarker/kis_roundmarkerop.*` (the
      `MuscariaOutline/Mode`, `Width` and `Color` settings). Five brushes in a new Outlines
      category: Outline Pen, Thick Outline, White Outline, Even Outline (no pressure) and
      Only Outline. The brush page shows Outline (round body or only the outline), Outline
      width, and Outline colour (black, white or the colour picked now): 120 brushes.
- [x] 7f. Custom brush from a picture: pick a photo or a selection, and it becomes a tip,
      with the new brush saved under Custom.
      Done 2026-12-20. On a brush's Shape tab, Picture opens a sheet with three choices:
      - where the picture comes from: a photo (the system picker), or this layer (the
        selection when there is one);
      - Brush colour (dark parts paint in the picked colour) or Its own colours (the picture
        is stamped as it is);
      - a name.
      The picture is shrunk to 300 px at most and saved as a brush tip. The new brush is a
      copy of the current one with that tip, at the current size, and it is listed under
      Custom, a new rail entry after Recent. Save as new also lists its copies there. Code:
      `makeFromPicture()` in `KisTouchBrushSettings.cpp`.
- [x] 7g. Import and export: open a `.bundle` or `.kpp` from Files or the share sheet, and
      export your custom brushes as a bundle.
      Done 2026-12-20 (`KisTouchBrushFiles.cpp`, patch 0013).
      - A brush file is known by what is in it, because links from Files often have no
        extension: a `.kpp` is a PNG with a "preset" text chunk; a `.bundle` is a zip whose
        mimetype is Krita's bundle type.
      - Import… in the brush rail picks a file.
      - Opening a brush file from Files, or sharing one to Muscaria, adds it too, whether or
        not the app is running. Patch 0013 sends brush files from Krita's file opening (at
        start-up and later) to the importer, takes shared files (ACTION_SEND) and adds the
        intent filters.
      - Added brushes go under Custom, and a message says how many.
      - Export… writes every Custom brush, with its brush tips, as "My brushes.bundle" and
        hands it to the share sheet (Files, Drive, Quick Share, email).
      - Patch 0013 also renames the app's and the activity's label from "Krita" to
        "Muscaria", which the share and open-with lists showed.
- [x] 7i. Delete and rename your own brushes under Custom (ibis has Delete and Edit there).
      Found in V7f. Done 2026-12-20: a brush listed under Custom gets Rename and Delete
      buttons on its settings page. Delete asks first, hides the brush the way Krita does
      (it can still be found in Advanced mode's resource manager) and picks G-Pen. Checked
      on the A15: a renamed brush keeps its new name after a restart, and a deleted one
      stays gone; with two brushes of the same name, deleting one keeps the other listed.
- [x] 7h. Test pass on the A15: every brush drawn with a finger, picker speed, and the
      favourites and recent lists surviving a restart, plus the V7 ibis comparison checks.
      Done 2026-12-20.
      - All 120 brushes: each was found by search, drawn with a 0.6 s swipe and undone; the
        panel header showed the right brush every time.
      - Every brush drew something, except the blenders, smudge and erasers, which leave
        nothing on an empty canvas, as they should.
      - The worst lag after the finger stops was 0.2 s (Wet Smear). Then Oil Bristle took
        0.1 s, and Impressionism, Watercolour Fringe, Trees and Clouds 0.08 s.
      - The brush panel draws in a single frame.
      - Favourites and Recent were the same after a restart.
      - Search now lists the name typed in full first, then names that start with it
        (typing "Pen" used to show Pencil first).
      - The V7 checks are above (V7a to V7g), and T6 is the tablet pass.

### Phase 8 — More of ibis Paint X's features
From a look at ibis Paint X's help pages and App Store listing (2026-12-19). ibis Premium costs
$2.99 a month or $27.99 a year; much of what it unlocks (tone curve, gradient map, levels,
adjustment layers, CMYK export, several palettes, custom shortcuts, canvas background colour,
animations of any size, audio) is free in Krita, so Muscaria only needs touch controls for
those. Cloud storage, the online gallery, rankings, AI features, 3D materials, ads and paid
extras stay out of scope. Everything is free and works offline.

- [x] 8a. Layers: adjustment layers (Krita filter layers and filter masks, editable later) and
      vector layers with a touch vector tool (move points, change width and colour). Both
      added from the layer panel's + menu. Done 2026-12-20:
  - [x] The Layers panel's + opens a menu: Paint layer, Vector layer, Adjustment layer…,
        Filter mask on this layer…. The last two show the filter tiles (without the comic
        generators), add the layer or mask with the filter's defaults and open Krita's
        settings for it, which show on the canvas while dragging.
  - [x] Adjustment layers and filter masks show an FX tile in the list (masks indented under
        their layer); tap the current one again, or More › Edit the adjustment…, to change
        it later. The eye hides it. Vector layers show a pen-path mark.
  - [x] Vector tile in the Tools panel: Draw (Krita's freehand path tool), Select (move,
        size, turn) and Points (drag single points), Width (the chosen shapes' lines, and the
        brush size for new ones), Colour: Line / Fill / No fill from the brush colour, and
        Delete chosen. Offers "Add a vector layer" when the layer isn't one.
  - [x] A shape bar over the canvas with the select and point tools: Move, Points, Delete,
        Done. Handles and grab distance are bigger for fingers (Misc HandleRadius 9,
        GrabSensitivity 24, set once).
- [x] 8b. Shapes: speech bubbles (round, cloud, spiky, with a tail you drag), thin and thick
      arrows, rounded rectangle, Bézier curve and polyline, in the Shapes tool panel.
      Done 2026-12-20:
  - [x] Shapes tile opens the Shapes panel. Draw: Rectangle, Rounded, Ellipse, Line,
        Polyline, Polygon, Curve (Bézier), with Style Outline / Filled / Both. On a paint
        layer they paint with the brush; on a vector layer they make shapes. Polyline,
        polygon and curve get a Done / Cancel bar, since a finger can't shift-click.
  - [x] Add: Bubble, Cloud, Spiky (white with a black line), Arrow and Thick arrow (brush
        colour), made as vector shapes on the vector layer (a new one if needed) in the
        middle of the view, selected for moving and sizing. The tail tip is a single point,
        so Points drags it with one finger; Text then adds the words.
  - Fixed on the way: new canvases were made at 21,600 dpi (Krita takes pixels per point,
    and the gallery passed 300), so shapes' and text's physical sizes were off. They're
    300 dpi now; older pictures keep theirs (Image › Properties changes it in Advanced mode).
- [x] 8c. Fill and erase tools (compared with ibis Paint's Bucket, 2026-12-19). Done
      2026-12-20; the copy pen is left for later (see below).
  - [x] Fill settings panel, opened from the Fill tile in the Tools panel (it switches the
        tool and stays open, with "‹ Tools" to go back). Basic: Fill with Colour / Pattern /
        Erase (with the pattern list), Strength, Expansion, Close gaps, Look at (Canvas /
        This layer / Line art). More: Swipe to fill more, Anti-aliasing, Opacity, Blend
        (Normal, Multiply, Screen, Overlay) and Reset. The brush size and opacity sliders
        hide while a fill tool is the tool. The settings are Krita's own: the panel writes
        the tool's config and patch 0014 makes the tool read it again, so Advanced mode
        shows the same.
  - [x] Line-art defaults on the first start: look at the whole canvas, Strength 20, grow
        2 px (stopping at the darkest pixel), close gaps 3 px, anti-aliasing on, swipe to
        fill similar areas.
  - [x] "Line art" button (a pen) beside alpha lock in the Layers panel; a marked layer
        shows the pen on its row. It sets Krita's grey colour label, which "Look at: Line
        art" reads. It's saved with the picture.
  - [x] Lasso fill (Krita's Enclose and Fill tool) in the Tools panel: draw a loop and the
        closed areas inside it are filled (not the ones the loop cuts through). Shape
        Lasso / Rectangle / Ellipse, Fills Inside lines / Everything, Then Fill / Erase,
        Look at, Close gaps; More has Strength, Expansion, Anti-aliasing, Opacity, Blend,
        Reset.
  - [x] Eraser bucket (Fill with: Erase), and Lasso eraser (its own tile: the lasso tool
        set to erase everything inside the loop).
  - [ ] Copy pen (Krita's clone brush): left for later. Krita picks the clone source with
        Ctrl+click, which a touch screen can't do, so it needs a "set source" step of its
        own.
  - Found while testing: since patch 0010 a finger release reached Krita as a copied,
    not "spontaneous", event, and Krita's outline tools treat that as a cancel, so
    Lasso select (and Lasso fill) never finished with a finger. Patch 0010 now narrows the
    real event to the stroke's finger instead of copying it.
  - Note: a fill on the same layer as the lines grows into their soft edges (that's the
    expansion), so repeated fills and erases there thin the lines; on a layer below or
    above the lines, with Look at Canvas or Line art, they stay as drawn.
- [x] 8d. Selection: select by colour range, grow and shrink the selection, and a selection
      layer you can paint on (Krita's local selection mask). Added to the selection bar.
  - Selection menu and the selection bar's More button: grow 5 / 20 px, shrink 5 / 20 px,
    soften the edge, border only, smooth; Colour select tool (Krita's select similar);
    Colour range Narrow / Medium / Wide / Very wide for it and the wand; Paint the
    selection (Krita's global selection mask, painted with the brush in red), and Stop
    painting the selection.
- [x] 8e. Array rulers: repeat a stroke in a row, a grid, or along a perspective line, as a
      new ruler type beside the 5a rulers.
  - Patch 0015 adds the three modes to Krita's multibrush tool (row: copies, spacing,
    angle; grid: across, down, two spacings; toward a point: copies, each smaller %, round
    a vanishing-point ruler or the canvas middle). Rulers menu › Repeat in a row / in a
    grid / toward a point opens its panel; Stop repeating goes back to the brush.
- [x] 8f. Filters, part 1: add Krita's own filters and layer styles that the panel doesn't
      show yet (stroke, outer and inner glow, bevel, drop shadow, satin, pixelate, unsharp
      mask, fisheye, twirl, polar coordinates, ripple).
  - Filters panel: new Distort (fisheye, twirl, polar, ripple, wave), Light, Effects (with
    Krita's small tiles, index colours, random pick, bump map) and More adjustments (auto
    contrast, normalise, high pass, reduce noise) groups, and a Layer style group. Layer
    style panel: stroke, drop shadow, outer and inner glow, bevel, satin, each with on/off
    and sliders, shown live, kept as Krita layer styles (and in PSD files); also from the
    layer panel's More menu. Krita has no brightness/contrast filter registered on Android.
- [x] 8g. Filters, part 2: new effect filters written for Muscaria: god rays, glitch, retro
      game (palette + pixels), chrome, bloom, cross filter (star glints), stained glass,
      extrude, anime and manga background, rain, QR code.
  - Our own effects (KisTouchEffects) with a preview and up to four sliders; tap the
    preview to move the middle. They change the current layer, inside the selection if
    there is one, as one undo step; rain and QR code add a new layer. The QR encoder
    (byte mode, level M, versions 1-10) matches the python qrcode library module for
    module on 28 texts and all 8 masks.
- [x] 8h. Canvas aids: a grid on the canvas, comic print guides (bleed and trim lines for
      the comic page size), canvas papers (paper textures shown under the drawing), and the
      reference window from the features list.
  - View menu: Grid and Grid size (25-400 px); Comic print guides (B5 page with 3 mm
    bleed: trim line, inner frame, corner marks, drawn over the canvas, not saved in the
    picture); Canvas paper (six papers on a locked Paper layer, No paper removes it);
    Reference window (a picture, or a snapshot of the canvas; drag the bar to move, the
    corner to resize, one finger to pan, pinch to zoom, double tap to fit, Pick colour).
- [x] 8i. Gallery: folders, reordering by drag, and a trash that keeps deleted artworks for
      30 days.
  - Folders (one level), Move to a folder…, Reorder artworks (drag; folders stay first,
    kept in a .order file per folder), Delete moves to the trash (Restore or Delete for
    good; emptied after 30 days, days left shown under each).
- [x] 8j. Files: PSD import and export from the back menu and the gallery, and moving all
      artworks to a new phone (export and import a zip of the artworks folder).
  - Export as PSD… in the back menu and an artwork's options, through the share sheet;
    PSD files open from Import a picture and save as a new .kra in My Gallery (an imported
    PNG or PSD is never written back over). Back up all artworks (zip)… and Add artworks
    from a backup… keep folders; names that clash get " (2)".
  - Not working: sharing a file from Muscaria to Muscaria itself (Krita says the share
    link doesn't exist). Use Import a picture instead.
- [x] 8k. Animation: video mode (frames that last several beats) and an audio track, using
      Krita's timeline audio.
  - Hold a frame › Show this frame for 1-12 beats (moves the later frames, one undo).
    Hold play › Add a sound… / Change the sound… / Mute / Remove (a copy is kept in the
    app's sounds folder). The last frame can't be held, as the strip ends at it.
- [x] 8l. Stylus: crosshair when the pen hovers, palm-rejection and pen-only settings, and a
      list of gestures and shortcuts in Settings.
  - Pen and touch (back menu and gallery settings): fingers and pen both draw, only the
    pen draws, or automatic (Krita's touch painting setting), and Crosshair where the pen
    hovers. Gestures and shortcuts… lists the finger, hold, back and keyboard gestures.
- [x] 8m. Test pass on the A15 for everything above, plus the V8 ibis comparison checks.
  - Still open: pen-only drawing and the hover crosshair need a real stylus; the copy pen
    from 8c is left for later; a file shared from Muscaria to itself doesn't open.
- [x] Release APK on GitHub: v0.2.0 (pre-release), the signed arm64-v8a APK from the
      003a9af build, with phases 7 and 8.
- [x] Release APK on GitHub: v0.3.0 (pre-release), the signed arm64-v8a APK from the
      3448ea5 build, with phase 9.

### Phase 9 — Editable shapes, as in ibis Paint X
In ibis Paint X (lesson 82, "Shape Tool", and the 14.0 and 14.1 release notes) a shape stays
live after it is drawn: an Edit shape button appears at the top, its handles change the form
and size, a rotate knob turns it, the colour and brush can still be changed, and ✓ (or picking
another tool) puts it down. In Muscaria the Line, Rectangle, Ellipse and Polygon tools paint
the moment the finger lifts, so a wrong shape has to be undone and drawn again. Krita has no
such step (it adjusts only while dragging, with Shift, Ctrl and Alt), so this is new code.
Follow ibis's behaviour; don't add constraints or snapping that ibis doesn't have.

- [x] 9a. A Shapes button in the top row, as ibis has, opening the Shapes panel. Its icon
      shows the chosen shape; an Off tile goes back to the brush. Tools › Shapes stays too.
- [x] 9b. The shape list matches ibis: Line, Rectangle, Rounded rectangle, Circle, Ellipse,
      Regular polygon (with a corner count), Curve, Polyline, Thin arrow and Speech bubble.
      New: Circle (an ellipse kept round) and Regular polygon. Our extra bubbles, thick
      arrow and Polygon stay.
- [x] 9c. Drawn by dragging, then left live: the shape shows with an Edit shape button at
      the top. Edit shape gives finger-sized handles: line ends, corners and sides, a rotate
      knob, and dragging inside moves it. Curve and Polyline points can be dragged too.
- [x] 9d. While it is live, changing the colour, brush, size or opacity changes it.
- [x] 9e. ✓ puts it down (one Undo removes it); picking another tool also puts it down, as
      in ibis. A Cancel next to ✓ throws it away (ibis's pages don't describe one; check
      whether ibis has it in V9 and drop ours if it doesn't).
- [x] 9f. Options as in ibis: "Draw line by brush" (on: the current brush's shape, size and
      opacity; off: a plain line), Fill with the current colour or a chosen fill colour, and
      anti-aliasing for fills. Brush opacity 0 with Fill gives a shape with no outline.
      These replace the current Style row (Outline, Filled, Both).
- [x] 9g. On a vector layer, ✓ makes a vector shape that stays editable with the Vector
      panel, as now; on a paint layer it becomes pixels.
- [x] 9h. Smart shape (in ibis it is Premium; free here): with Shapes off and Smart shape
      on, holding still at the end of a brush stroke turns it into the nearest line, circle,
      ellipse, rectangle, regular polygon, curve or polyline, shown dashed. Dragging before
      lifting changes its angle and size; after lifting it is live as in 9c, with the other
      guesses as icons to swap to. Settings: hold time (0.1–5 s) and how strongly curves and
      polylines are smoothed.
- [x] 9i. Test pass on the A15 and `tab10`, plus check V9 below.
      Done (2026-12-21): all 11 kinds drawn, edited and put down on the A15 (a wide canvas)
      and `tab10`; Fill off, brush colour and a chosen colour; a plain line; a vector layer
      (Undo takes the shape away); Smart shape from a held wobbly circle, with Regular
      polygon and Ellipse offered and swapped to; switching to the brush puts a live
      polyline down. Notes: the shape bar (Edit shape, ✓, Cancel and the smart-shape
      guesses) sits at the bottom left with the other shape buttons, not at the top as in
      ibis. Anti-aliasing for fills was dropped: Krita's shape painting has no switch for
      it and always smooths. Fixed on the way: Krita asks the active tool to end or cancel
      its stroke whenever any stroke starts or autosave runs, so only our own ✓ and Cancel
      put a shape down or throw it away; and a crash when opening the Smart tab.

## ibis Paint X comparison checks (verifiers)
Each phase 7 and 8 step is ticked only after its check below passes. A check does the same
task in ibis Paint X and in Muscaria, one after the other on the Galaxy A15, and compares them.

**How a check runs**
1. Write down the task, for example "pick a soft airbrush and set it to 30 px".
2. Do the task in ibis, then in Muscaria, from the same starting screen (an open canvas).
   Use the same finger or `adb shell input` taps in both.
3. Record for each app:
   - taps to finish;
   - seconds to finish (for panels: from tap to the panel drawn);
   - a screenshot of each important screen.
4. Pass when:
   - every part of the task can be done in Muscaria;
   - Muscaria needs no more than ibis's taps + 1;
   - Muscaria takes no more than 1.5× ibis's time (and never over 1 s for a panel to open);
   - text and touch targets are at least as large as ibis's;
   - the result on the canvas matches in kind (a filled area has no white rim, a bubble
     has a tail, and so on).
5. Note each check's result in this file: the date, the numbers for both apps, and any
   gap. A gap gets fixed in the same step, or becomes a new roadmap item.

**Rules**
- Screenshots of ibis stay in `reference/` (it is in `.gitignore`). Never commit or publish
  them; never copy ibis's icons, brushes, art or text into Muscaria.
- Never tap ads, Premium, sign-in or the online gallery in ibis. For a Premium-only feature,
  compare against ibis's help pages instead, and say so in the result.
- Use ibis Paint X 14.1.8 (the version in `reference/ibis-14.1.8`) until it is updated on
  purpose; write the version in each result.

**Checks for phase 7**
- [x] V7a. Brush picker:
      - open the brush list;
      - find a brush by category, then by search ("pen");
      - mark a favourite and find it again in Favourites;
      - pick a recent brush;
      - change size and opacity in the panel.
      Also compare: rows per screen, how readable the previews and names are, the time to
      open the list the first time and the second time, and whether the keyboard covers
      search results.
      Result 2026-12-20 (ibis 14.1.8, A15): passes after one fix.
      - Taps: open, Ink, pick, search, pick a result: ibis 6 (its first tap on a result
        only closes the keyboard), Muscaria 5. Favourite: ibis + then Custom (2, and it
        makes a copy), Muscaria ☆ then Favourites (2). Recent: ibis has none, Muscaria 2.
      - Time to open the list (screen video, 60 fps): ibis 0.40 s with its slide-in;
        Muscaria 0.18 s the first time, under 0.05 s after.
      - Keyboard: both put the search box on the keyboard with the results above it.
      - Size (gap, fixed): rows were 64 points with 13 px names, 24 px star and ›, against
        ibis's 75-point rows, about 18 px names and 45-point round buttons. Now 80-point
        rows, 17 px names and sizes, 44-point round ☆ and › buttons, 15 px rail labels;
        about 4 rows on screen, as in ibis.
      - Also fixed: sizes were missing on rows whose preview came from the cache.
      - Left for 7c: Krita's "Ink" set holds two erasers, and the quick brushes (Basic-1
        and its kind) show Krita's icon instead of a stroke. ibis jumps to a search result's
        category after picking it; Muscaria stays on the results, which is fine.
- [x] V7b. Brush settings: change taper, spacing, angle-follows-stroke, jitter, texture and
      pressure on one brush, save it as a new brush, then reset the original. Compare the
      taps for each setting, and whether the preview updates as you drag.
      Result 2026-12-20 (ibis 14.1.8, A15; ibis's settings were only looked at, not changed):
      passes after two fixes.
      - Taps for one setting: ibis ›, tab, drag (3); Muscaria the same (3). Save as new:
        Muscaria 2 (the button, then Save in the name box); Reset 1.
      - Preview: ibis redraws while dragging; Muscaria when the slider is let go (a preview
        drawn by Krita's engine takes about 0.1 s, too slow for every move).
      - Tabs: ibis has Basic, Fade, Shape, Jitter, Type, Dynamic and Settings with long
        scrolling pages; Muscaria's four tabs fit on the phone without scrolling.
      - Fixed: labels were 15 px against ibis's larger text (now 17 px); ibis has Speed →
        Opacity (now "Fainter when fast").
      - Checked on the canvas: scatter, start taper, texture, square tip with follow stroke;
        Reset brought the brush back; Save as new kept the copy and reset the original.
      - Gaps left: ibis has end thickness and start/end opacity (Krita can't end-taper),
        hue/colour jitter, and a tip picker on its Shape tab (for 7f).
- [x] V7c. Library: for each category in 7c, draw the same S-curve with ibis's closest brush
      and ours, and put the screenshots side by side. Pass when each ibis category has at
      least one Muscaria brush of the same kind (pencil, nib pen, watercolour that mixes,
      and so on), and no Muscaria brush lags behind a finger on the A15.
      Result 2026-12-20 (ibis 14.1.8, A15): passes, with three ibis categories left to later
      steps. ibis's stroke previews (from its search, so nothing was drawn in ibis) were put
      beside ours for pencil, pen, marker, airbrush, watercolour, oil, pastel, star, blur and
      hair.
      - ibis's 22 categories: Simple, Sketch, Comic, Ink, Airbrush, Watercolor (Flat and
        Texture), Paint, Markers, Pastel, Brushes, Hair, Light, Digital, Pointillism, Plants,
        Materials, Stamps and Special each have Muscaria brushes of the same kind. Hair,
        Pointillism and Materials were missing, so six brushes were added for them.
      - Left: Outlines (7e), Chains (7d), solid star stamps (7d) and Vector (vector layers,
        phase 8).
      - Lag: a 0.6 s swipe with 39 of the heaviest brushes (colour smudge, bristles, big
        airbrushes, hatching, spray, stamps, filters). Four lagged by 0.15–0.5 s
        (Cross Hatching, Hatching, Watercolour Fringe, Detail Paint); they were made smaller
        or given wider spacing, and then finished within about 0.1 s of the finger
        stopping. Impressionism varied (0.05–0.15 s) and was made smaller again: recheck it
        in 7h. ibis's own lag wasn't measured.
- [x] V7d. Pattern brushes: chain, lace, stitches, stars and leaves drawn along a curve in
      both apps. Pass when ours follow the curve without gaps or overlaps at the corners,
      and mono tips take the current colour as ibis's do.
      Result 2026-12-20 (A15): passes except on tight bends. ibis was compared from its
      search previews, not by drawing, because ibis keeps each artwork's drawing history.
      - All of ours follow an S-curve, with no gaps between repeats.
      - Where the curve bends tighter than one repeat (a chain link), the straight links
        stick out at the bend, also on a smooth 72-point path. Stamped strips always do
        this; drawing a bigger curve or a smaller brush avoids it.
      - In red, Stars and Chain draw red, and Flowers keep their own pink.
      - ibis has several chains, an ornate lace, stitches in five widths (two-colour
        "lighter colour" ones), leaves, leaf outlines and flower stamps, but no rope. Its
        pattern brushes start at 120 px; ours started too small to read, so they were
        made about 1.5 times bigger. Chain, Rope, Stars and Clouds lag 0.03 s.
      - Not matched yet: two-colour stitches (7e's two-colour brushes) and outline
        versions of the stamps.
- [x] V7e. Outline brush: the same stroke over a coloured background and over an older
      stroke in both apps. Pass when the outline stays round in tight turns, crossings join
      the way ibis's do, and drawing keeps up with a fast finger.
      Result 2026-12-20 (A15): pass. ibis was looked at in its search previews only.
      - A curl with three loops keeps a round, even outline, and its crossings join with no
        outline inside.
      - A second stroke's outline goes over the first.
      - White Outline shows on a pink fill.
      - Lag is 0.02 s for Outline Pen, 0.05 s for Thick Outline and 0.03 s for Only Outline.
      - ibis has Outline, Outline (Fade), Only Outline (Connect), Only Outline (Part) and
        Blurring Outline. Ours match Outline and Only Outline (Connect). Not matched:
        Fade (a tapering outline), Part (crossings that don't join) and Blurring.
- [x] V7f. Custom brush: make a brush from a photo and from a selection in both apps.
      Compare the taps and how the tip looks (size, edges, the colour or mono choice).
      Result 2026-12-20 (A15): passes. ibis was only looked at: its Custom tab and menu, not
      its picture steps, which need a custom brush to be made first.
      - From the layer: a star shape drawn with Shape Fill became a brush (Brush colour). It
        paints red stars when red is picked, and still works after restarts. Taps: ›, Shape,
        Picture, This layer, Make (5).
      - From a photo: a test picture from Download became a brush that keeps its colours.
        Taps: the same, plus A photo, Its own colours and the picked file (7 in all).
      - ibis: a brush gets onto its Custom tab with "+" on a Basic brush, then Edit changes
        it, and its Shape tab picks the tip (seen in V7b). That is at least as many taps.
      - Gaps: ibis can delete custom brushes (new item 7i); a photo stamped with its own
        colours keeps its background, with no option to remove it.
- [x] V7g. Import and export: open a brush file from Files and from the share sheet, then
      export a bundle. ibis uses its own format, so compare only the steps, not the files.
      Result 2026-12-20 (A15): passes.
      - Import… with a `.kpp`: added, 2 taps after Import….
      - A `.bundle` opened from the Files app, with Muscaria closed and then running: added,
        "Added 1 brush".
      - A `.kpp` shared from Files to Muscaria: added.
      - Export… opens the share sheet with "My brushes.bundle". Shared back to Muscaria, its 4
        brushes were added; pulled from the phone, the file has the presets and tips in
        their folders, a title and a preview.
      - ibis moves brushes as QR-code pictures (its ⋮ menu: Import and Export Brush QR Code).
        Muscaria uses Krita's own files, which other Krita apps can read too.
      - Fixed while checking:
        - links from Muscaria's own share folder couldn't be opened (Qt refuses the app's
          own content:// links), so they're read from the folder;
        - bundles in folders twice deep (`brushes/brushes/`);
        - no title in the exported bundle;
        - Krita's own renaming gives a repeated name `x._1bundle`; Muscaria picks
          `x (2).bundle`;
        - an imported `.kpp` is now named after the brush in it.
- [x] V7h. All of phase 7 again on a fresh install, after a restart, in one go.
      Result 2026-12-20: passes, on a wiped `tab10` emulator (`tablet.sh start tab10
      fresh`), after the A15 pass in 7h. On the phone a fresh install would have deleted
      the art saved in the app.
      - 7a, 7c–7e: all 120 brushes were found by search and drew a stroke. Every panel
        header showed the right brush, with the same results as the phone.
      - 7b: a setting was changed and saved; Reset then threw away a later, unsaved
        change.
      - 7f: a filled triangle on the layer became a stamp, and its brush outline is a
        triangle too. A photo from Download became a brush in its own colours.
      - 7g: a `.kpp` was added with Import…. Export… offered Muscaria in the share sheet,
        and sharing back said no brush was new; the bundle held all three Custom brushes
        and their tips.
      - 7i: a brush was renamed, and one was deleted after the question.
      - After a restart, Custom, Favourites and Recent were all kept.
      - Fixed: renaming a brush took it off Recent and Favourites, which go by name. Rename
        now updates all three lists.
      - Known: exporting and then importing on the same device stores a second copy of
        each brush, which shows as one while the copies match. Renaming one then shows
        both after a restart, under the old and the new name.

**Checks for phase 8**
- [x] V8a. Layers: add an adjustment layer (hue, then levels), edit it later, and hide it;
      add a vector layer, draw, then move a point and change its width. Compare the taps and
      whether the change shows while dragging.
      Passed 2026-12-20 on the A15 (ibis only looked at): Layers › + › Adjustment layer… ›
      Hue / Saturation (3 taps, like ibis's add-layer menu) opened its settings, and the
      canvas changed while dragging Lightness; tapping the layer again showed 70; the eye hid
      it. Levels fits the phone and also shows while dragging. A filter mask (Invert) went
      under its layer. A vector line drawn with Draw took 84 px from Width; the bubble tail
      point dragged with one finger. Saved and reopened, all three layer kinds came back.
- [x] V8b. Shapes: a round, a cloud and a spiky speech bubble with a dragged tail, a thick
      arrow, a rounded rectangle and a Bézier curve. Compare the taps and how easy the tail
      and handles are to grab with a finger.
      Passed 2026-12-20 on the A15 and tab10: each bubble or arrow is 3 taps (Tools, Shapes,
      the tile) and lands selected in the middle; Points, then a drag, moves the tail. Rounded,
      Rectangle, Ellipse, Filled style, Polyline and Curve (with Done) all drew. Unlike ibis,
      a bubble is placed and then sized rather than dragged out, and the tail is dragged in
      Points rather than with its own handle.
- [x] V8c. Fill: on one line-art drawing (with soft edges and a few small gaps), fill five
      closed areas, one gapped area and a group of areas with swipe-to-fill or a surrounding
      fill, then erase one fill with the eraser bucket. Zoom to 400% on the edges. Pass when
      Muscaria leaves no white rim and no leaks where ibis leaves none, with the same
      settings found in the fill panel.
      Passed 2026-12-20 on the A15 and tab10: one tap per closed area, no leaks; the gapped
      box leaked at Close gaps 3 px and filled cleanly at 32 px; swipe to fill more filled
      three areas in one drag; Lasso fill filled only the circle inside its loop; the eraser
      bucket and Lasso eraser each removed a fill. At 100% enlarged 4x the fill meets the
      line with no white rim. ibis was only looked at, not drawn in (it holds the user's
      art), so its side is the 2026-12-19 Bucket comparison.
- [x] V8d. Selection: select a colour range, grow and shrink it by 5 px, and paint on the
      selection layer. Compare the taps and the edge of the selection.
      Passed 2026-12-21 on the A15 (ibis only looked at): Selection › Colour select tool, one
      tap picked every matching stroke at once; the selection bar's More › Grow by 20 px
      grew it (2 taps, as ibis's selection toolbar); Paint the selection with nothing
      selected painted the stroke in red, and Stop painting the selection turned it into a
      selection with marching ants round the painted shape.
- [x] V8e. Array rulers: a row of fence posts, a grid of tiles and windows along a
      perspective line. Pass when each repeat lands where ibis's does.
      Passed 2026-12-21 on the A15: one stroke made five evenly spaced fence posts (Copies 5,
      Spacing 300 px); a short stroke made a 5 × 3 grid; Repeat toward a point made five
      corners, each 80% the size of the last, closing in on the canvas middle. Stop
      repeating went back to single strokes. Compared with ibis's help pages (not drawn in
      ibis): its array ruler also repeats in a row, a grid and toward a point.
- [x] V8f-g. Filters: apply each new filter in both apps to the same picture where ibis has
      one. Compare the taps, the preview speed while dragging a slider, and the time to apply
      to a full canvas. Filters ibis has only in Premium are compared to its help pages.
      Passed 2026-12-21 on the A15, against ibis's help pages: every new tile has a live
      preview picture in the Filters panel (Layers › FX, 2 taps, as ibis). Twirl's preview
      follows the sliders and a tap moves its middle; Apply on a full 2048 px layer was done
      within a few seconds (not timed exactly), and undo brought the layer back. Drop shadow changed the canvas while
      sliding Distance, stayed after Done and followed the twirled lines. QR code updates
      as you type and adds its own layer.
- [x] V8h. Canvas aids: show the grid, the comic print guides and a paper texture, and open
      the reference window. Check that the guides fit the comic page size in both apps.
      Passed 2026-12-21 on the A15: View › Grid drew a 100 px grid; Comic print guides drew
      the trim line, the dashed inner frame and corner marks (B5 with 3 mm bleed, as ibis's
      comic templates); Kraft paper went under the drawing and No paper took it away; the
      reference window showed the canvas, moved by its bar and panned with one finger.
      Fixed while testing: its buttons didn't answer a finger (the window took the touch),
      and its ✕ showed as a box on this phone (now the word Close).
- [x] V8i. Gallery: make a folder, move three artworks into it, reorder them by drag, delete
      one and restore it from the trash. Compare the taps.
      Passed 2026-12-21 on the A15 (with test artworks; the user's own were only reordered
      and put back): New folder… (2 taps and a name), hold › Move to a folder… › Tests
      (3 taps, as ibis's Move), Reorder artworks with a drag, Delete › Yes put it in the
      trash with "30 days" under it, Restore put it back in its folder. Fixed while testing:
      Krita's autosave files (name.kra-autosave.kra) showed as artworks.
- [x] V8j. Files: export a layered drawing as PSD, open that PSD in the other app, and check
      that layers, names, opacity, blend modes and hidden layers survive both ways.
      Passed 2026-12-21 on the A15 (Muscaria both ways; ibis not used, it holds the user's
      art): Export as PSD… gave a 2048 px PSD with "Background" hidden and "Layer 1" at
      47% Multiply (read back with a PSD layer-record reader); importing it showed the same
      names, 47%, Multiply and the hidden eye, and the drop shadow style came back too.
      Saving an imported PSD now makes a new .kra in My Gallery. The zip backup held all
      artworks and folders; Add artworks from a backup… restored one into its folder.
- [x] V8k. Animation: a 12-frame animation with a frame held for 3 beats and an audio track,
      exported as video. Compare the taps and that the sound stays in sync.
      Passed 2026-12-21 on the A15 with a shorter animation (3 drawn frames): hold a frame ›
      Show this frame for › 3 beats moved the later frames to 4 and 5 (keyframes 0, 3, 4 in
      the .kra); hold play › Add a sound… attached a WAV and play opened an audio player.
      Export animation… (MP4) gave 5 video frames at 8 fps with an AAC track of the same
      length starting with the first frame; frames 1-3 of the video are the same picture.
      Fixed while testing: Krita's Android file proxy deleted any sound given as a plain
      file path (patch 0016), so the copied sound vanished as soon as it was attached.
- [x] V8l. Stylus: if a stylus is at hand, check the hover crosshair, palm rejection and
      pen-only drawing; otherwise compare the settings and gesture list screens.
      Passed 2026-12-21 on the A15 without a stylus: Pen and touch shows the three modes and
      the crosshair switch; with Only the pen draws, a finger moved the canvas instead of
      drawing. adb's pretend stylus drew a full line with Fingers and pen both draw, but
      only a dot in pen-only mode, so pen-only drawing and the hover crosshair still need a
      real pen to check. Gestures and shortcuts… lists fingers, holding, Back and keyboard
      keys and scrolls to its OK button.
- [x] V8m. All of phase 8 again in one go, with the results in this file.
      Done 2026-12-21 on the A15 on the final build (0045): 8a-8c from their own passes,
      8d-8l as above. The user's two artworks were only reordered and put back; the test
      artworks, folders, sounds and Downloads files were removed afterwards.
- [x] V9. Editable shapes: in Muscaria draw a line, a rectangle, a circle and a regular
      polygon; with Edit shape move a line end, resize and turn the rectangle, change the
      brush size and colour, then ✓. Try a smart shape from a held stroke. Compare with
      ibis's Shape tool by looking only (opening its Shape window and reading its help
      pages; nothing drawn or saved in the user's ibis): the taps to reach each shape, how
      easy the handles are to grab with a finger, whether ibis has a Cancel, and whether
      the result matches the preview.
      Checked 2026-12-21 against ibis's Shape Tool lesson (ibispaint.com lecture no=214),
      not its Shape window: that needs an artwork open in ibis, and ibis keeps drawing
      history in its artworks. The same: shape button whose icon shows the shape, an Off
      tile, drag to draw, Edit shape, handles and a rotate knob, ✓ or another tool puts it
      down, Draw line by brush, Fill with the current colour or a chosen one, opacity 0
      for no outline, vector layers stay editable, Smart shape by holding (0.1–5 s, curve
      and polyline strength, dashed guess, drag to turn and size, other guesses to swap
      to). Different: ibis's lesson names no Cancel (ours is kept: the user chose to keep
      it on 2026-12-21), ibis has a Shape priority list for Smart shape (ours has none), and
      ibis's bar is at the top.

## Open questions
- Which tablet will we test on? Until one is chosen, the emulator on the Deck (T1-T7).
- Public or private GitHub repo during development? (Public is required once the APK is shared.)
- Does Krita's Android build include Qt Quick and ffmpeg? Yes to both (checked in phase 1).
