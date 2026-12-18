# Soupfly's Krita

A touch-first painting app for Android phones and tablets: Krita's painting engine with an
interface and workflow in the style of ibis Paint X. Our own name, icons, brushes and materials.

- [ROADMAP.md](ROADMAP.md): the feature list (what is doable and how) and the phases.
- `prototype/`: phase 0, a browser mockup of the touch interface that you can actually draw in.

## Try the prototype on the phone

```sh
prototype/serve.sh 192.168.0.37:41567   # adb serial of the phone; leave it running
```

This serves the prototype on port 8777, forwards that port to the phone over adb, and opens it
in Chrome. In Chrome's menu, choose **Add to Home screen** to run it full screen without the address bar.

The layout follows ibis Paint X's workflow (see [LAYOUT.md](LAYOUT.md)): a bottom toolbar
(Brush/Eraser, Tool selection, Properties, Colour, Full screen, Undo, Redo, Layer, Back), a top-right
group (View, Selection, Stabilizer, Shape, Ruler, Material), size and opacity sliders on the left, and
My Gallery with a big preview.

What works: 10 brushes in categories with favourites and Basic/Fade/Shape/Dynamic settings; eraser;
smudge; blur; bucket (tolerance, reference layer, expand); eyedropper (button, tool, long press);
move layer; stabilizer (real time or after, force fade); colour circle with HSB/RGB sliders, palette
and 100-colour history; layers with drag to reorder, blend modes, clipping, alpha lock, opacity,
clear, invert, flip, merge, import photo, white to transparent, background colour or transparency;
two-finger tap undo, three-finger tap redo, second finger cancels a stroke; gallery with share,
PNG export, duplicate and delete; palm rejection setting. Items marked "soon" are on the roadmap.
