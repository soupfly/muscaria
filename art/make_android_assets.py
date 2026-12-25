#!/usr/bin/env python3
"""Make Muscaria's Android launcher icons and splash picture from the logo image.

Writes into build/overlay/, which build-apk.sh copies over Krita's source tree.
Run from the repository root: python3 art/make_android_assets.py
"""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "art" / "logo-original.jpg"
OUT = ROOT / "build" / "overlay"
RES = OUT / "packaging" / "android" / "apk" / "res"

# Where the fly and easel are in logo-original.jpg (no lettering).
SCENE = (412, 100, 960, 512)
# The splash picture's crop (4:3): the scene and the lettering, with a little room.
SPLASH = (318, 64, 1064, 624)
DENSITIES = {"mdpi": 1, "hdpi": 1.5, "xhdpi": 2, "xxhdpi": 3, "xxxhdpi": 4}


def border_colour(im, box):
    """The median colour around the edge of box: the picture's background there."""
    x0, y0, x1, y1 = box
    px = [im.getpixel((x, y)) for x in range(x0, x1, 4) for y in (y0, y1 - 1)]
    px += [im.getpixel((x, y)) for y in range(y0, y1, 4) for x in (x0, x1 - 1)]
    return tuple(sorted(c[i] for c in px)[len(px) // 2] for i in range(3))


def padded(im, box, side, fill_frac):
    """The box from im, centred on a square of its background colour.

    The box's edges fade into that colour, so there is no seam.
    fill_frac is how much of the square's width the box takes.
    """
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    big = int(max(w, h) / fill_frac)
    bg = border_colour(im, box)
    tile = Image.new("RGB", (big, big), bg)
    fade = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(fade)
    edge = 24
    for i in range(edge):
        d.rectangle((i, i, w - 1 - i, h - 1 - i), fill=int(255 * (i + 1) / edge))
    tile.paste(im.crop(box), ((big - w) // 2, (big - h) // 2), fade)
    return tile.resize((side, side), Image.LANCZOS)


def masked(img, shape):
    img = img.convert("RGBA")
    m = Image.new("L", img.size, 0)
    d = ImageDraw.Draw(m)
    s = img.size[0]
    if shape == "round":
        d.ellipse((0, 0, s - 1, s - 1), fill=255)
    else:
        d.rounded_rectangle((0, 0, s - 1, s - 1), radius=int(s * .22), fill=255)
    img.putalpha(m)
    return img


def main():
    im = Image.open(SRC).convert("RGB")
    bg = border_colour(im, SCENE)
    bg_hex = "#%02X%02X%02X" % bg
    for name, k in DENSITIES.items():
        d = RES / f"mipmap-{name}"
        d.mkdir(parents=True, exist_ok=True)
        s = int(48 * k)
        # Older launchers: whole icon, rounded square and circle.
        # (Krita's debug build uses the "next" icon names, so both get our picture.)
        for base in ("ic_launcher", "ic_launcher_next"):
            masked(padded(im, SCENE, s, .92), "square").save(d / f"{base}.webp", lossless=True)
            masked(padded(im, SCENE, s, .80), "round").save(d / f"{base}_round.webp", lossless=True)
        # Adaptive icon foreground: 108dp, with the scene inside the 66dp safe circle.
        padded(im, SCENE, int(108 * k), .64).save(d / "ic_launcher_foreground.png")
    any26 = RES / "mipmap-anydpi-v26"
    any26.mkdir(parents=True, exist_ok=True)
    for name in ("ic_launcher", "ic_launcher_round", "ic_launcher_next", "ic_launcher_next_round"):
        (any26 / f"{name}.xml").write_text(
            '<?xml version="1.0" encoding="utf-8"?>\n'
            '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
            '    <background android:drawable="@color/muscaria_icon_background" />\n'
            '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
            '</adaptive-icon>\n')
    vals = RES / "values"
    vals.mkdir(parents=True, exist_ok=True)
    (vals / "muscaria_colors.xml").write_text(
        '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n'
        f'    <color name="muscaria_icon_background">{bg_hex}</color>\n</resources>\n')
    # Splash picture, with the lettering. Android scales it to the splash window's
    # width, so it is cropped close: the less background, the bigger the logo.
    splash_dir = OUT / "krita" / "data" / "splash"
    splash_dir.mkdir(parents=True, exist_ok=True)
    im.crop(SPLASH).resize((1280, 960), Image.LANCZOS).save(
        splash_dir / "muscaria_splash.jpg", quality=90)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
