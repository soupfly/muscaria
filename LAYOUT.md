# Layout to mirror (ibis Paint X workflow)

Source: ibis Paint's official English tutorial pages (read 2026-12-18): toolbar and tool
selection (no=04), undo and eraser (no=08), colour window (no=11), stabilizer (no=50),
settings (no=81), brush parameters (no=118), gestures (no=151), layer window (no=156),
start creating (no=03). Pages are at https://ibispaint.com/lecture/index.jsp?no=NN&lang=en.

We copy the **layout and workflow** only. Icons, colours, brushes, names and art are ours.
Items marked *(memory)* were not described in the pages and come from memory of the app:
check them against the real app.

## Canvas screen
- **Main toolbar (bottom), left to right:** Brush/Eraser toggle · Tool selection · Properties ·
  Colour · Full screen · Undo · Redo · Layer · Back.
- **Top right, left to right:** View menu · Selection area · Stabilizer · Shape · Ruler · Material.
- **Left side:** brush size and opacity sliders, eyedropper button *(memory)*.

## Windows
- **Tool selection:** Transform, Magic wand, Lasso, Filter, Brush, Eraser, Smudge, Blur,
  Special pen, Bucket, Vector, Text, Frame divider, Eyedropper, Canvas. Popup with 1–3 columns.
- **Properties:** settings of the current tool. For brushes: the brush window with the brush
  list and parameter tabs Basic, Fade, Shape, Jitter, Type, Dynamic, Settings (we have Basic,
  Fade, Shape, Dynamic). Brush categories and favourites *(memory)*.
- **Colour:** current and previous colour, colour circle with an HSB box, hex field, H/S/B
  sliders (or R/G/B), opacity slider, HSB/Palette switch, palette (add by dropping the colour
  in), history of up to 100 colours filled in automatically by drawing and filling.
- **Stabilizer:** "set for current brush", method Real time (Constant, Fast strokes) or After
  (one slider; corrected when the pen lifts), Force fade (start length, end length, smooth or
  linear shape).
- **Layer:** list rows with show/hide, thumbnail and a reorder handle; command buttons (clear,
  invert colour, move, flip horizontally, flip vertically, merge down, delete); add row (add
  layer, import photo, flip canvas horizontally, flip canvas vertically); clipping, alpha lock,
  opacity, blend mode; menu (white to transparent grey/colour, rename, save layer as
  transparent PNG, duplicate); background (colour, transparent light, transparent dark).
- **Back:** Back to My Gallery, Settings (plus our save and export items).
- **Settings:** two-finger tap undo, three-finger tap redo, quick eyedropper on long press and
  its time, palm rejection (stylus only), undo messages.

## Gestures
Two-finger drag pans, pinch zooms, twist rotates. Two-finger tap undo, three-finger tap redo.
Long press with the brush picks a colour. A second finger touching while drawing cancels the
stroke.

## My Gallery *(memory)*
Large preview of the selected artwork with its details, a strip of thumbnails, and a bottom bar
(new canvas, open, share, export, duplicate, delete).

## Checked on the real app (ibis Paint X 14.1.8, Galaxy A15, 2026-12-18)

Screenshots are in `reference/` (kept out of git; they are ibis's screens). Where this differs
from the sections above, this section wins.

**Start screen:** logo, My Gallery and Online Gallery buttons, Premium/help/settings at the top
right, daily ranking below. My Gallery is one tap in.

**My Gallery:** top bar Back · "My Gallery (n)" · Select; Cloud Sync switch; grid of artworks;
bottom bar + (new) · info · play (time-lapse) · share · ⋮ · Edit. **+** opens a "New" list:
Folder, Import Picture, then sizes (Custom, HD = screen size, 1:1, 3:4, 9:16, header, stamp,
vertical) and print sizes.
  With artworks, My Gallery opens on a **big view** of one artwork with "Title: …" and
  "Time: …" (drawing time) under it; swipe sideways for the next one, flick up or down for the
  **list view** (a grid of thumbnails with titles). ⋮ opens Recently Deleted and save-folder
  options. Select picks several artworks.

**Canvas screen:**
- Top row of round grey buttons floating over the canvas, left to right:
  **Undo · Redo** · View · Selection · Stabilizer (hand icon) · Shape · Ruler · Material.
- **Two horizontal sliders** above the bottom bar: size (value on the left, − slider +) and
  opacity (same, checkered track). Not vertical, not on the left side.
- **Bottom bar, 7 buttons:** Brush/Eraser swap · current tool · size circle (Properties, shows
  the size) · colour square · ↓ Full screen · Layer (shows the layer number) · ← Back.
- Undo and redo are **not** in the bottom bar.
- Full screen hides the sliders and fades both bars to outlines; ↓ becomes ↑ to come back.
- The phone's Back key opens the Back menu.

**Windows:** all are dark grey panels with rounded corners floating over the canvas, anchored
to their button (a small pointer), not light bottom sheets. The opening button turns into a ⌄.
- **Tool selection:** narrow popup, 2 columns, icon above label, same 15 tools.
- **Brush:** left half of the screen. Big stroke preview with the brush name; tabs Basic ·
  Custom · Online + search; a **vertical category rail on the left** (All, Simple, Sketch,
  Comic, Ink, Vector, …); rows with stroke preview, size, **+** and **›**; Thickness and
  Opacity sliders with −/+ at the bottom.
- **Colour:** previous|current swatch top right; hue ring with a **diamond** (rotated square)
  inside; hex; R G B sliders with −/+; alpha slider; bottom tabs Palette · RGB · HSB.
- **Layer:** left column (canvas preview, + add, copy, flip H, flip V, camera import); middle
  list (a "Selection Layer" row first, each layer: thumbnail, number, eye, opacity %, blend,
  ≡ handle; background row: white, light checker, dark checker, none); **right rail** clear
  (checker), invert, move, flip H, flip V, merge down, delete, FX, ⋮; bottom clipping, alpha
  lock, blend dropdown, then opacity −/slider/+.
- **Back:** small popup above the ← button: Get Premium, How to Use, Settings, Save Image,
  Back to My Gallery.
- **View:** Reference Window, Grid (+ Grid Settings), Manga Manuscript (+ settings), Display
  When Zoomed: Smooth | Pixelated.
- **Stabilizer:** Set for Current Brush; Method Real Time | After; Constant and Fast Strokes
  (both **OFF** by default); Use Legacy Stabilization; Fade section with its own Set for
  Current Brush, Force Fade (**off** by default), Start/End Length in **%** (40%).
- **Material:** All · Favorites · History tabs + search; category list with thumbnails and counts.
