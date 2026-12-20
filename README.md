<p align="center"><img src="art/logo.png" alt="Muscaria: a fly in a paint-spattered apron painting a soup can" width="520"></p>

# Muscaria

A touch-first painting app for Android phones and tablets: Krita's painting engine with an
interface and workflow in the style of ibis Paint X. Our own name, icons, brushes and materials.

- [ROADMAP.md](ROADMAP.md): the feature list (what is doable and how) and the phases.
- `art/`: the logo (`logo.png`, cropped from `logo-original.jpg`) and the app icon (`icon.png`).
- `prototype/`: phase 0, a browser mockup of the touch interface that you can actually draw in.

## Try the prototype on the phone

```sh
prototype/serve.sh PHONE_ADB_SERIAL   # from `adb devices`; leave it running
```

This serves the prototype on port 8777, forwards that port to the phone over adb, and opens it
in Chrome. In Chrome's menu, choose **Add to Home screen** to run it full screen without the address bar.

The layout follows ibis Paint X 14.1.8 as checked on a phone (see [LAYOUT.md](LAYOUT.md)): a start
screen, My Gallery with a big view and a list view, round buttons along the top (Undo, Redo, View,
Selection, Stabilizer, Shape, Ruler, Material), size and opacity sliders above a 7-button bottom bar
(Brush/Eraser, Tool, Properties, Colour, Full screen, Layer, Back), and dark windows that float next
to the button that opened them.

What works: 120 brushes in twelve categories (pencils, inks, markers, airbrush, watercolour,
paint, pastels, comic, outlines, patterns, stamps, blur and erase), including two-colour
outline pens. Make your own brush from a photo or from the layer, and import or export
brushes as Krita `.kpp` and `.bundle` files (from Files, the share sheet, or the brush panel) with stroke previews, search, favourites, recent and
simple Basic/Shape/Jitter/Texture settings; eraser;
smudge; blur; bucket (tolerance, reference layer, expand); eyedropper (button, tool, long press);
move layer; stabilizer (real time or after, force fade); colour circle with HSB/RGB sliders, palette
and 100-colour history; layers with drag to reorder, blend modes, clipping, alpha lock, opacity,
clear, invert, flip, merge, import photo, white to transparent, background colour or transparency;
two-finger tap undo, three-finger tap redo, second finger cancels a stroke; gallery with share,
PNG export, duplicate and delete; palm rejection setting. Items marked "soon" are on the roadmap.

## Name, Krita and licence

Muscaria is based on [Krita](https://krita.org), the free painting program made by the Krita
community and the Krita Foundation. It is not made or endorsed by them, and "Krita" is their
trademark, so the app has its own name and icon. Its layout is inspired by how ibis Paint X
works; none of ibis Paint's code, icons or artwork is used, and it is not connected to ibis.

Muscaria is free software under the GNU General Public License, version 3 or later (see
[LICENSE](LICENSE)), the same licence as Krita.

The Muscaria Brushes are made from Krita 3's and 4's default brushes (CC0), by David Revoy
(Deevad), Timothée Giet and Ramon Miranda, with brushes derived from Razvanc, Radian, Wolthera,
Storm, Scottyp and others, plus a few brush tips of our own.
