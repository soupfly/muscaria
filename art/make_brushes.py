#!/usr/bin/env python3
"""Make Muscaria's brush bundle from Krita 4's default brushes (CC0).

Each Muscaria brush starts from one of Krita's default presets, gets a new
name, a size that suits a phone canvas, and our own thumbnail.
Writes build/overlay/krita/data/bundles/Muscaria_Brushes.bundle.

Usage, from the repository root:
    python3 art/make_brushes.py PATH/TO/Krita_4_Default_Resources.bundle [SHEET.png]
SHEET.png, if given, gets a contact sheet of the thumbnails.
The Krita 4 bundle is in Krita's source at krita/data/bundles/.
"""
import hashlib
import io
import math
import random
import re
import struct
import sys
import zipfile
import zlib
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter
from PIL.PngImagePlugin import PngInfo

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build" / "overlay" / "krita" / "data" / "bundles" / "Muscaria_Brushes.bundle"
TAG = "Muscaria"

NAVY = (30, 58, 86)
TEAL = (38, 140, 150)
GOLD = (222, 170, 40)
PINK = (225, 90, 130)
RED = (196, 60, 50)
CREAM = (251, 249, 244)

# name, Krita 4 preset it starts from, size, thumbnail style, colour, extra params.
# size: a diameter in pixels for round brushes, or a scale for image-tip brushes.
BRUSHES = [
    ("Pencil", "c)_Pencil-2", 8, "grain", NAVY, {}),
    ("Soft Pencil", "c)_Pencil-4_Soft", None, "grain", (90, 90, 100), {}),
    ("G-Pen", "d)_Ink-3_Gpen", 8, "hard", NAVY, {}),
    ("Fineliner", "d)_Ink-2_Fineliner", 6, "even", NAVY, {}),
    # Krita's chisel marker gets its width from pen tilt; a finger has none.
    ("Marker", "e)_Marker_Chisel_Smooth", 40, "marker", GOLD, {"PressureSize": "false"}),
    ("Airbrush", "b)_Airbrush_Soft", 200, "air", PINK, {}),
    ("Watercolour", "j)_Watercolor_Texture", 0.4, "wet", TEAL, {"spacing": "0.2", "FlowValue": "0.3"}),
    ("Oil Paint", "i)_Wet_Paint", 50, "paint", RED, {}),
    ("Crayon", "h)_Chalk_Grainy", None, "chalk", TEAL, {}),
    ("Blender", "k)_Blender_Basic", 60, "blend", None, {"Texture/Pattern/Enabled": "false"}),
    ("Pixel Pen", "u)_Pixel_Art", 2, "pixel", NAVY, {}),
    ("Eraser", "a)_Eraser_Circle", 40, "erase", None, {}),
    ("Soft Eraser", "a)_Eraser_Soft", 150, "erase_soft", None, {}),
]


# ---- reading and writing .kpp files (a PNG with the settings in a text chunk)

def read_kpp(data):
    i, out = 8, {}
    while i < len(data):
        n, kind = struct.unpack(">I4s", data[i:i + 8])
        body = data[i + 8:i + 8 + n]
        i += 12 + n
        if kind in (b"tEXt", b"zTXt"):
            key, _, value = body.partition(b"\0")
            if kind == b"zTXt":
                value = zlib.decompress(value[1:])
            out[key.decode()] = value.decode()
    return out


def param_re(name):
    return re.compile(r'(<param (?:type="string" )?name="%s"(?: type="string")?><!\[CDATA\[)(.*?)(\]\]>)'
                      % re.escape(name), re.S)


def get_param(xml, name):
    m = param_re(name).search(xml)
    return m and m.group(2)


def set_param(xml, name, value):
    rx = param_re(name)
    if rx.search(xml):
        return rx.sub(lambda m: m.group(1) + value + m.group(3), xml, count=1)
    return xml.replace("</Preset>", '<param name="%s" type="string"><![CDATA[%s]]></param> </Preset>'
                       % (name, value), 1)


def resize(xml, size):
    bd = get_param(xml, "brush_definition")
    if size is None or bd is None:
        return xml
    if 'type="auto_brush"' in bd:
        bd = re.sub(r'diameter="[\d.]+"', 'diameter="%g"' % size, bd, count=1)
    else:
        bd = re.sub(r'scale="[\d.]+"', 'scale="%g"' % size, bd, count=1)
    return set_param(xml, "brush_definition", bd)


def fix_pattern_path(xml):
    # Some Krita 4 presets name their pattern by the author's own file path.
    path = get_param(xml, "Texture/Pattern/PatternFileName")
    if path and "/" in path:
        xml = set_param(xml, "Texture/Pattern/PatternFileName", path.rstrip("/").split("/")[-1])
    return xml


def write_kpp(thumb, xml):
    info = PngInfo()
    info.add_text("version", "2.2")
    info.add_text("preset", xml, zip=True)
    buf = io.BytesIO()
    thumb.save(buf, "PNG", pnginfo=info)
    return buf.getvalue()


# ---- thumbnails: a short stroke drawn in the brush's style

def dab(r, hardness):
    """A round brush mark of radius r, as a mask. hardness 1 is a sharp edge."""
    s = max(2, int(r * 2 + 4))
    m = Image.new("L", (s, s), 0)
    c = s / 2
    px = m.load()
    for y in range(s):
        for x in range(s):
            d = math.hypot(x + .5 - c, y + .5 - c) / max(r, .5)
            if d < 1:
                v = 1 if d < hardness else (1 - d) / (1 - hardness) if hardness < 1 else 1
                px[x, y] = int(255 * max(0, min(1, v)))
    return m


def stroke_points(n=80, size=200):
    pts = []
    for i in range(n):
        t = i / (n - 1)
        x = size * (.14 + .72 * t)
        y = size * (.55 - .18 * math.sin(t * 2 * math.pi))
        pts.append((x, y, t))
    return pts


def draw_stroke(canvas, colour, rmax, hardness, alpha, taper=True, grain=0.0, step=1, seed=1):
    rnd = random.Random(seed)
    layer = Image.new("L", canvas.size, 0)
    for x, y, t in stroke_points()[::step]:
        r = rmax * ((.35 + .65 * math.sin(math.pi * t)) if taper else 1)
        m = dab(r, hardness)
        layer.paste(255, (int(x - m.size[0] / 2), int(y - m.size[1] / 2)),
                    Image.composite(m, Image.new("L", m.size, 0), m))
    if grain:
        noise = Image.effect_noise(canvas.size, 90).point(lambda v: 255 if v > 255 * grain else 0)
        layer = Image.composite(layer, Image.new("L", canvas.size, 0), noise)
    layer = layer.point(lambda v: int(v * alpha))
    canvas.paste(Image.new("RGB", canvas.size, colour), (0, 0), layer)


def thumbnail(style, colour):
    im = Image.new("RGB", (200, 200), CREAM)
    if style == "hard":
        draw_stroke(im, colour, 9, .9, 1)
    elif style == "even":
        draw_stroke(im, colour, 5, .9, 1, taper=False)
    elif style == "grain":
        draw_stroke(im, colour, 7, .7, .9, grain=.35)
    elif style == "chalk":
        draw_stroke(im, colour, 14, .8, .95, grain=.5)
    elif style == "marker":
        draw_stroke(im, colour, 16, .95, .55, taper=False)
        draw_stroke(im, colour, 16, .95, .35, taper=False, seed=2)
    elif style == "air":
        layer = Image.new("RGB", im.size, CREAM)
        draw_stroke(layer, colour, 26, 0, .8)
        im = layer.filter(ImageFilter.GaussianBlur(10))
    elif style == "wet":
        layer = Image.new("RGB", im.size, CREAM)
        draw_stroke(layer, colour, 20, .6, .45)
        im = layer.filter(ImageFilter.GaussianBlur(2))
        draw_stroke(im, colour, 20, .97, .25)
    elif style == "paint":
        draw_stroke(im, colour, 18, .8, 1, taper=False)
        draw_stroke(im, (240, 200, 120), 7, .6, .6, taper=False)
    elif style == "blend":
        d = ImageDraw.Draw(im)
        d.rectangle((20, 40, 100, 160), fill=TEAL)
        d.rectangle((100, 40, 180, 160), fill=GOLD)
        band = im.crop((40, 60, 160, 140)).filter(ImageFilter.GaussianBlur(14))
        mask = Image.new("L", band.size, 0)
        ImageDraw.Draw(mask).ellipse((0, 0, band.size[0] - 1, band.size[1] - 1), fill=255)
        im.paste(band, (40, 60), mask.filter(ImageFilter.GaussianBlur(6)))
    elif style == "pixel":
        small = Image.new("RGB", (40, 40), CREAM)
        d = ImageDraw.Draw(small)
        pts = [(int(x / 5), int(y / 5)) for x, y, _ in stroke_points()]
        for x, y in pts:
            d.point((x, y), fill=colour)
        im = small.resize((200, 200), Image.NEAREST)
    elif style in ("erase", "erase_soft"):
        d = ImageDraw.Draw(im)
        d.rectangle((24, 30, 176, 170), fill=(170, 190, 205))
        if style == "erase":
            draw_stroke(im, CREAM, 14, .9, 1, taper=False)
        else:
            mask = Image.new("RGB", im.size, (0, 0, 0))
            draw_stroke(mask, (255, 255, 255), 20, 0, 1, taper=False)
            im.paste(CREAM, (0, 0), mask.convert("L").filter(ImageFilter.GaussianBlur(7)))
    return im


# ---- the bundle

def manifest(entries):
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" '
             'manifest:version="1.2">',
             ' <manifest:file-entry manifest:media-type="application/x-krita-resourcebundle" '
             'manifest:full-path="/"/>']
    for kind, path, data, tagged in entries:
        md5 = hashlib.md5(data).hexdigest()
        head = (' <manifest:file-entry manifest:media-type="%s" manifest:full-path="%s" '
                'manifest:md5sum="%s"' % (kind, path, md5))
        if tagged:
            lines += [head + ">", "  <manifest:tags>", "   <manifest:tag>%s</manifest:tag>" % TAG,
                      "  </manifest:tags>", " </manifest:file-entry>"]
        else:
            lines.append(head + "/>")
    lines.append("</manifest:manifest>")
    return "\n".join(lines) + "\n"


META = """<?xml version="1.0" encoding="UTF-8"?>
<meta:meta>
 <meta:generator>Muscaria art/make_brushes.py</meta:generator>
 <meta:bundle-version>1</meta:bundle-version>
 <dc:author>Muscaria, from Krita 4's default brushes by Deevad, Ramon Miranda, Razvanc, Radian, Wolthera, Storm, Scottyp and others</dc:author>
 <dc:title>Muscaria Brushes</dc:title>
 <dc:description>Muscaria's first brushes for drawing on a phone: pencils, pens, a marker, an airbrush, paints, a blender, a pixel pen and erasers. Made from Krita 4's default brushes (CC0).</dc:description>
 <meta:initial-creator>Muscaria</meta:initial-creator>
 <dc:creator>Muscaria</dc:creator>
 <meta:creation-date>18/12/2026</meta:creation-date>
 <meta:dc-date>18/12/2026</meta:dc-date>
 <meta:meta-userdefined meta:name="license" meta:value="CC-0"/>
 <meta:meta-userdefined meta:name="website" meta:value="https://github.com/soupfly/muscaria"/>
</meta:meta>
"""


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    src = zipfile.ZipFile(sys.argv[1])
    entries, tips = [], set()
    for name, base, size, style, colour, extra in BRUSHES:
        orig = read_kpp(src.read("paintoppresets/%s.kpp" % base))
        xml = orig["preset"]
        head = re.search(r"<Preset [^>]*>", xml).group(0)
        xml = xml.replace(head, re.sub(r' name="[^"]*"', ' name="%s"' % name, head), 1)
        xml = fix_pattern_path(resize(xml, size))
        for k, v in extra.items():
            if k == "spacing":  # an attribute of the brush tip, not a param
                bd = re.sub(r' spacing="[\d.]+"', ' spacing="%s"' % v, get_param(xml, "brush_definition"), count=1)
                xml = set_param(xml, "brush_definition", bd)
            else:
                xml = set_param(xml, k, v)
        for tip in filter(None, (get_param(xml, "requiredBrushFilesList") or "").split(";")):
            tips.add(tip)
        fname = "paintoppresets/Muscaria_%s.kpp" % name.replace(" ", "_")
        entries.append(("paintoppresets", fname, write_kpp(thumbnail(style, colour), xml), True))
    have = set(src.namelist())
    for tip in sorted(tips):
        if "brushes/" + tip in have:
            entries.append(("brushes", "brushes/" + tip, src.read("brushes/" + tip), False))
        else:
            print("note: tip %s is not in the source bundle" % tip)

    icon = Image.open(ROOT / "art" / "icon.png").convert("RGB").resize((256, 256), Image.LANCZOS)
    buf = io.BytesIO()
    icon.save(buf, "PNG")

    OUT.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/x-krita-resourcebundle",
                   compress_type=zipfile.ZIP_STORED)
        for _, path, data, _ in entries:
            z.writestr(path, data)
        z.writestr("preview.png", buf.getvalue())
        z.writestr("meta.xml", META)
        z.writestr("META-INF/manifest.xml", manifest(entries))
    print("wrote %s: %d brushes, %d brush tips" % (OUT.relative_to(ROOT), len(BRUSHES), len(tips)))

    # A contact sheet of the thumbnails, to look at.
    sheet = Image.new("RGB", (7 * 110, 2 * 110), (60, 60, 60))
    for i, (_, path, data, _) in enumerate(e for e in entries if e[0] == "paintoppresets"):
        sheet.paste(Image.open(io.BytesIO(data)).resize((100, 100)), (5 + 110 * (i % 7), 5 + 110 * (i // 7)))
    return sheet


if __name__ == "__main__":
    sheet = main()
    if len(sys.argv) == 3:
        sheet.save(sys.argv[2])
