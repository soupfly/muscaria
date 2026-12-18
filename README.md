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

What works: pen, inking pen, pencil, marker, soft brush, airbrush and dot scatter brushes; eraser;
fill with tolerance; eyedropper (button or long press); move layer; pinch zoom and rotate; two-finger
tap undo and three-finger tap redo; stabilizer; start taper; side size and opacity sliders; layers
with blend modes, clipping, alpha lock, opacity, merge and reorder; colour picker with recent colours;
gallery saved in the browser; PNG export and share; stylus-only mode; hide interface.
