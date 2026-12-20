#!/usr/bin/env python3
"""Make Muscaria's brush bundle from Krita 3's and 4's default brushes (CC0).

Each Muscaria brush starts from one of Krita's default presets, gets a new
name, a size that suits a phone canvas, a category tag and our own thumbnail.
A few use brush tips drawn here (TIPS).
Writes build/overlay/krita/data/bundles/Muscaria_Brushes_2.bundle. A changed
bundle needs a new file name (patch 0005 copies ours in when one is missing
and removes the ones a version no longer ships).

Usage, from the repository root:
    python3 art/make_brushes.py KRITA_BUNDLES_FOLDER [SHEET.png]
KRITA_BUNDLES_FOLDER is krita/data/bundles in Krita's source, which holds
Krita_3_Default_Resources.bundle and Krita_4_Default_Resources.bundle.
SHEET.png, if given, gets a contact sheet of the thumbnails.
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
OUT = ROOT / "build" / "overlay" / "krita" / "data" / "bundles" / "Muscaria_Brushes_2.bundle"
TAG = "Muscaria"

NAVY = (30, 58, 86)
TEAL = (38, 140, 150)
GOLD = (222, 170, 40)
PINK = (225, 90, 130)
RED = (196, 60, 50)
CREAM = (251, 249, 244)

# Categories, in the order the brush panel shows them. Each brush gets the tag
# "Muscaria" and its category's tag, "Muscaria: <category>".
CATEGORIES = ["Pencils", "Inks", "Markers", "Airbrush", "Watercolour", "Paint", "Pastels",
              "Comic", "Patterns", "Blur & Erase"]
COLOURS = {"Pencils": (70, 70, 84), "Inks": NAVY, "Markers": GOLD, "Airbrush": PINK,
           "Watercolour": TEAL, "Paint": RED, "Pastels": (150, 110, 190), "Comic": (20, 20, 24),
           "Patterns": (60, 130, 90), "Blur & Erase": None}

# name, source preset ("3:" Krita 3's default bundle, "4:" Krita 4's), size, thumbnail
# style, category, extra params.
# size: a diameter in pixels for round tips or a scale for picture tips; None keeps it.
# extra: params to set; "spacing" is the tip's spacing, "tip" one of our own tips (TIPS).
# Sizes suit a phone canvas, and nothing needs pen tilt, which a finger hasn't got.
# Sizes were checked on a Galaxy A15: a 0.6 s swipe finishes drawing within 0.1 s of the
# finger stopping (the hatching engine slows down as it grows, so it is kept small).
# Krita 3's pastels use a pattern Krita no longer installs: use one of Krita 4's.
ROCK = {"Texture/Pattern/PatternFileName": "14_texture-rock.png", "Texture/Pattern/Name": "14_texture-rock.png",
        "Texture/Pattern/PatternMD5": "", "Texture/Pattern/Pattern": ""}

BRUSHES = [
    # -- Pencils (10)
    ("Pencil", "4:c)_Pencil-2", 8, "grain", "Pencils", {}),
    ("Soft Pencil", "4:c)_Pencil-4_Soft", None, "grain", "Pencils", {}),
    ("Hard Pencil", "4:c)_Pencil-1_Hard", 6, "grain", "Pencils", {}),
    ("Mechanical Pencil", "4:c)_Pencil-1_Hard", 3, "even", "Pencils", {}),
    ("2B Pencil", "3:Pencil_2B", 7, "grain", "Pencils", {}),
    ("4B Pencil", "4:c)_Pencil-3_Large_4B", 14, "grain", "Pencils", {}),
    ("Light Pencil", "3:Pencil_HB", None, "grain", "Pencils", {}),
    ("Shading Pencil", "4:c)_Pencil-6_Quick_Shade", None, "chalk", "Pencils", {}),
    ("Coloured Pencil", "3:Pencil_texture", None, "grain", "Pencils", {}),
    ("Charcoal Pencil", "4:h)_Charcoal_Pencil_Medium", 12, "chalk", "Pencils", {}),
    # -- Inks (16)
    ("G-Pen", "4:d)_Ink-3_Gpen", 8, "hard", "Inks", {}),
    ("Fineliner", "4:d)_Ink-2_Fineliner", 6, "even", "Inks", {}),
    ("Precision Pen", "4:d)_Ink-1_Precision", 3, "hard", "Inks", {}),
    ("Fine Nib", "4:d)_Ink-3_Gpen", 4, "hard", "Inks", {}),
    ("Nib Pen", "3:Ink_gpen_10", 10, "hard", "Inks", {}),
    ("Bold Nib", "3:Ink_gpen_25", 18, "hard", "Inks", {}),
    ("Rough Pen", "4:d)_Ink-4_Pen_Rough", 7, "grain", "Inks", {}),
    ("Ballpoint", "3:Ink_ballpen", 5, "even", "Inks", {}),
    ("Technical Pen", "3:Ink_circle_05", 4, "even", "Inks", {}),
    ("Round Pen", "3:Ink_circle_10", 12, "even", "Inks", {}),
    ("Brush Pen", "3:Ink_brush_25", 20, "hard", "Inks", {}),
    ("Rough Brush", "4:d)_Ink-7_Brush_Rough", 25, "grain", "Inks", {}),
    ("Sumi Brush", "4:d)_Ink-8_Sumi-e", None, "hard", "Inks", {}),
    ("Bleeding Ink", "3:Basic_tip_gaussian", 10, "wet", "Inks", {}),
    ("Sketch Pen", "3:Layout_pen", 5, "even", "Inks", {}),
    ("Pixel Pen", "4:u)_Pixel_Art", 2, "pixel", "Inks", {}),
    # -- Markers and felt pens (8)
    # Krita's chisel marker gets its width from pen tilt; a finger has none.
    ("Marker", "4:e)_Marker_Chisel_Smooth", 40, "marker", "Markers", {"PressureSize": "false"}),
    ("Fine Marker", "4:e)_Marker_Details", 12, "marker", "Markers", {}),
    ("Dry Marker", "4:e)_Marker_Dry", 30, "marker", "Markers", {}),
    ("Felt Pen", "4:b)_Basic-2_Opacity", 16, "marker", "Markers", {}),
    ("Brush Marker", "4:b)_Basic-5_Size_Opacity", 24, "marker", "Markers", {}),
    ("Highlighter", "4:l)_Adjust_Multiply", 30, "marker", "Markers", {}),
    ("Block Marker", "3:Block_basic", 40, "marker", "Markers", {}),
    ("Layout Marker", "3:Layout_block", 30, "marker", "Markers", {}),
    # -- Airbrush and soft shading (8)
    ("Airbrush", "4:b)_Airbrush_Soft", 200, "air", "Airbrush", {}),
    ("Fine Airbrush", "4:b)_Airbrush_Soft", 60, "air", "Airbrush", {}),
    ("Even Airbrush", "3:Airbrush_linear", 150, "air", "Airbrush", {}),
    ("Pressure Airbrush", "3:Airbrush_pressure", 200, "air", "Airbrush", {}),
    ("Grainy Airbrush", "3:Airbrush_linear_noisy", 150, "air", "Airbrush", {}),
    ("Soft Round", "3:Basic_tip_soft", 60, "air", "Airbrush", {}),
    ("Gaussian Brush", "3:Basic_tip_gaussian", 50, "air", "Airbrush", {}),
    ("Glow", "3:FX_glow_add", 150, "air", "Airbrush", {}),
    # -- Watercolour and wet paint (12); the colour smudge ones mix the colours they touch
    ("Watercolour", "4:j)_Watercolor_Texture", 0.4, "wet", "Watercolour",
     {"spacing": "0.2", "FlowValue": "0.3"}),
    ("Watercolour Fringe", "4:j)_Watercolor_Fringe", 35, "wet", "Watercolour", {}),
    ("Hard Wash", "4:j)_Waterpaint_Hard_Edges", None, "wet", "Watercolour", {}),
    ("Soft Wash", "4:j)_Waterpaint_Soft_Edges", None, "wet", "Watercolour", {}),
    ("Wet Brush", "3:Basic_wet", 40, "wet", "Watercolour", {}),
    ("Wet Soft Brush", "3:Basic_wet_soft", 60, "wet", "Watercolour", {}),
    ("Wet Round", "4:i)_Wet_Circle", 40, "wet", "Watercolour", {}),
    ("Water Blender", "3:Smudge_water", 50, "wet", "Watercolour", {}),
    ("Textured Wash", "4:i)_Wet_Textured_Soft", None, "wet", "Watercolour", {}),
    ("Mixing Brush", "3:Basic_mix", 40, "wet", "Watercolour", {}),
    ("Soft Mix", "3:Basic_mix_soft", 60, "wet", "Watercolour", {}),
    ("Wet Smear", "4:i)_Wet_Smear", 50, "wet", "Watercolour", {}),
    # -- Oil, gouache and acrylic (10)
    ("Oil Paint", "4:i)_Wet_Paint", 50, "paint", "Paint", {}),
    ("Detail Paint", "4:i)_Wet_Paint_Details", 12, "paint", "Paint", {"spacing": "0.1"}),
    ("Wet Bristles", "4:i)_Wet_Bristles", None, "paint", "Paint", {}),
    ("Rough Bristles", "4:i)_Wet_Bristles_Rough", None, "paint", "Paint", {}),
    ("Palette Knife", "4:i)_Wet_Knife", 50, "paint", "Paint", {}),
    ("Oil Bristle", "3:Oils_bristle", 0.8, "paint", "Paint", {}),
    ("Gouache", "3:Basic_mix", 30, "paint", "Paint", {"OpacityValue": "1"}),
    ("Flat Acrylic", "4:f)_Bristles-5_Flat", None, "paint", "Paint", {}),
    ("Glaze", "4:f)_Bristles-4_Glaze", None, "paint", "Paint", {}),
    ("Large Bristles", "4:f)_Bristles-3_Large_Smooth", None, "paint", "Paint", {}),
    # -- Crayon, pastel and dry media (8)
    ("Crayon", "4:h)_Chalk_Grainy", None, "chalk", "Pastels", {}),
    ("Soft Chalk", "4:h)_Chalk_Soft", None, "chalk", "Pastels", {}),
    ("Chalk Detail", "4:h)_Chalk_Details", None, "chalk", "Pastels", {}),
    ("Pastel", "3:Pastel_texture_large", 60, "chalk", "Pastels", ROCK),
    ("Thin Pastel", "3:Pastel_texture_thin", 1.0, "chalk", "Pastels", ROCK),
    ("Charcoal", "4:f)_Charcoal_Rock_Soft", None, "chalk", "Pastels", {}),
    ("Charcoal Stick", "4:h)_Charcoal_pencil_large", 32, "chalk", "Pastels", {}),
    ("Dry Brush", "4:g)_Dry_Brushing", None, "chalk", "Pastels", {}),
    # -- Comic tools (10)
    ("Hatching", "3:Hatch_diag_S", 80, "hatch", "Comic", {}),
    ("Cross Hatching", "3:Hatch_cross_regular", 50, "hatch", "Comic", {}),
    ("Screentone", "4:y)_Screentones_Regular", 40, "tone", "Comic", {}),
    ("Dot Tone", "3:Screentones", 56, "tone", "Comic", {}),
    ("Pressure Tone", "4:y)_Screentone_Pressure", 55, "tone", "Comic", {}),
    ("Tone Eraser", "3:Screentones_eraser", 56, "erase", "Comic", {}),
    ("Speed Lines", "4:b)_Basic-6_Details", 0.6, "speed", "Comic",
     {"tip": "muscaria_speed_line.png", "spacing": "0.08", "PressureSize": "false",
      "PressureOpacity": "false", "PressureScatter": "true", "ScatterValue": "0.6",
      "ScatterSensor": '<!DOCTYPE params> <params id="fuzzy"> <curve>0,0;1,1;</curve> </params> ',
      "Scattering/AxisX": "false", "Scattering/AxisY": "true"}),
    ("Flash Burst", "4:b)_Basic-6_Details", 0.5, "flash", "Comic",
     {"tip": "muscaria_flash.png", "spacing": "1.5", "PressureSize": "false",
      "PressureOpacity": "false", "PressureRotation": "true",
      "RotationSensor": '<!DOCTYPE params> <params id="fuzzy"> <curve>0,0;1,1;</curve> </params> '}),
    ("Shape Fill", "4:t)_Shapes_Fill", None, "fill", "Comic", {}),
    ("Fill Pen", "3:Fill_circle", 40, "even", "Comic", {}),
    # -- Pattern and effect brushes (18; 7d adds our own)
    ("Starfield", "4:y)_Texture_Starfield", None, "dots", "Patterns", {}),
    ("Sparkles", "4:z)_Stamp_Sparkles", None, "dots", "Patterns", {}),
    ("Hearts", "4:z)_Stamp_Hearts", None, "dots", "Patterns", {}),
    ("Bubbles", "4:z)_Stamp_Shoujo_Bubbles", None, "dots", "Patterns", {}),
    ("Bokeh", "4:z)_Stamp_Bokeh", None, "dots", "Patterns", {}),
    ("Leaves", "4:z)_Stamp_Leaves", None, "dots", "Patterns", {}),
    ("Grass", "4:z)_Stamp_Grass", None, "dots", "Patterns", {}),
    ("Herbs", "4:z)_Stamp_Herbals", None, "dots", "Patterns", {}),
    ("Trees", "4:z)_Stamp_Stylised_Tree", None, "dots", "Patterns", {}),
    ("Snow", "4:y)_Texture_Snow_Pile", None, "dots", "Patterns", {}),
    ("Splatter", "4:y)_Texture_Splat", None, "dots", "Patterns", {}),
    ("Spray Paint", "4:y)_Texture_Spray", None, "dots", "Patterns", {}),
    ("Hair Strands", "4:y)_Texture_Hair", None, "dots", "Patterns", {}),
    ("Fur", "3:Sketch_fur", 60, "dots", "Patterns", {}),
    ("Pointillism", "4:v)_Texture_Pointillism", 80, "dots", "Patterns", {}),
    ("Impressionism", "4:v)_Texture_Impressionism", 0.2, "dots", "Patterns", {}),
    ("Wood Grain", "4:y)_Texture_Wood_Fiber", None, "dots", "Patterns", {}),
    ("Scales", "4:y)_Texture_Reptile", 80, "dots", "Patterns", {}),
    # -- Blur, smudge and erasers (7)
    ("Blender", "4:k)_Blender_Basic", 60, "blend", "Blur & Erase", {"Texture/Pattern/Enabled": "false"}),
    ("Soft Blender", "4:k)_Blender_Blur", 60, "blend", "Blur & Erase", {}),
    ("Smudge", "4:k)_Blender_Smear", 50, "blend", "Blur & Erase", {}),
    ("Blur", "4:x)_Filter_Blur", 60, "blend", "Blur & Erase", {}),
    ("Eraser", "4:a)_Eraser_Circle", 40, "erase", "Blur & Erase", {}),
    ("Soft Eraser", "4:a)_Eraser_Soft", 150, "erase_soft", "Blur & Erase", {}),
    ("Fine Eraser", "4:a)_Eraser_Small", 10, "erase", "Blur & Erase", {}),
]


# ---- our own brush tips: black on white, as Krita's own picture tips are

def tip_speed_line():
    """One long thin line, thickest in the middle; scattered across the stroke."""
    im = Image.new("L", (240, 9), 255)
    d = ImageDraw.Draw(im)
    for x in range(240):
        t = x / 239
        h = 3.6 * math.sin(math.pi * t) ** 0.6
        d.line((x, 4.5 - h, x, 4.5 + h), fill=0)
    return im


def tip_flash():
    """A manga flash: thin spikes around an empty middle."""
    big = Image.new("L", (800, 800), 255)
    d = ImageDraw.Draw(big)
    rnd = random.Random(7)
    for i in range(72):
        a = 2 * math.pi * i / 72 + rnd.uniform(-.02, .02)
        r0, r1 = rnd.uniform(150, 230), rnd.uniform(330, 395)
        w = rnd.uniform(3, 6)
        ca, sa = math.cos(a), math.sin(a)
        px, py = -sa * w, ca * w
        d.polygon([(400 + ca * r0, 400 + sa * r0), (400 + ca * r1 + px, 400 + sa * r1 + py),
                   (400 + ca * r1 - px, 400 + sa * r1 - py)], fill=0)
    return big.resize((200, 200), Image.LANCZOS)


TIPS = {"muscaria_speed_line.png": tip_speed_line, "muscaria_flash.png": tip_flash}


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
            try:
                out[key.decode("latin-1")] = value.decode()
            except UnicodeDecodeError:  # tEXt is Latin-1; Krita writes UTF-8 but not always
                out[key.decode("latin-1")] = value.decode("latin-1")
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
    internal = re.compile(r'(<param type="internal" name="%s">)([^<]*)(</param>)' % re.escape(name))
    if internal.search(xml):
        return internal.sub(lambda m: m.group(1) + value + m.group(3), xml, count=1)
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
    elif style == "hatch":
        d = ImageDraw.Draw(im)
        for i in range(-10, 20):
            x = i * 12
            d.line((x, 170, x + 110, 30), fill=colour, width=2)
        mask = Image.new("L", im.size, 0)
        draw_stroke(mask.convert("RGB"), (255, 255, 255), 30, .9, 1, taper=False)
        m2 = Image.new("RGB", im.size, (0, 0, 0))
        draw_stroke(m2, (255, 255, 255), 30, .9, 1, taper=False)
        im = Image.composite(im, Image.new("RGB", im.size, CREAM), m2.convert("L"))
    elif style == "tone":
        m2 = Image.new("RGB", im.size, (0, 0, 0))
        draw_stroke(m2, (255, 255, 255), 30, .9, 1, taper=False)
        dots = Image.new("RGB", im.size, CREAM)
        d = ImageDraw.Draw(dots)
        for y in range(0, 200, 8):
            for x in range((y // 8) % 2 * 4, 200, 8):
                d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=colour)
        im = Image.composite(dots, im, m2.convert("L"))
    elif style == "speed":
        d = ImageDraw.Draw(im)
        rnd = random.Random(3)
        for i in range(14):
            y = 40 + i * 9 + rnd.uniform(-3, 3)
            x0 = rnd.uniform(10, 60)
            d.line((x0, y, x0 + rnd.uniform(90, 140), y), fill=colour, width=2)
    elif style == "flash":
        tip = tip_flash().resize((180, 180), Image.LANCZOS)
        im.paste(colour, (10, 10), tip.point(lambda v: 255 - v))
    elif style == "fill":
        d = ImageDraw.Draw(im)
        d.polygon([(40, 150), (60, 50), (120, 40), (165, 90), (150, 160), (90, 170)], fill=colour)
    elif style == "dots":
        d = ImageDraw.Draw(im)
        rnd = random.Random(5)
        for x, y, t in stroke_points()[::3]:
            r = rnd.uniform(3, 9)
            ox, oy = rnd.uniform(-14, 14), rnd.uniform(-14, 14)
            d.ellipse((x + ox - r, y + oy - r, x + ox + r, y + oy + r), fill=colour)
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
    for kind, path, data, tags in entries:
        md5 = hashlib.md5(data).hexdigest()
        head = (' <manifest:file-entry manifest:media-type="%s" manifest:full-path="%s" '
                'manifest:md5sum="%s"' % (kind, path, md5))
        if tags:
            lines += [head + ">", "  <manifest:tags>"]
            lines += ["   <manifest:tag>%s</manifest:tag>" % t.replace("&", "&amp;") for t in tags]
            lines += ["  </manifest:tags>", " </manifest:file-entry>"]
        else:
            lines.append(head + "/>")
    lines.append("</manifest:manifest>")
    return "\n".join(lines) + "\n"


META = """<?xml version="1.0" encoding="UTF-8"?>
<meta:meta>
 <meta:generator>Muscaria art/make_brushes.py</meta:generator>
 <meta:bundle-version>2</meta:bundle-version>
 <dc:author>Muscaria, from Krita 3's and 4's default brushes by Deevad, Timothée Giet, Ramon Miranda, Razvanc, Radian, Wolthera, Storm, Scottyp and others</dc:author>
 <dc:title>Muscaria Brushes</dc:title>
 <dc:description>Muscaria's brushes for drawing on a phone: pencils, inks, markers, airbrushes, watercolours, paints, pastels, comic tools, pattern brushes, blenders and erasers. Made from Krita 3's and 4's default brushes (CC0).</dc:description>
 <meta:initial-creator>Muscaria</meta:initial-creator>
 <dc:creator>Muscaria</dc:creator>
 <meta:creation-date>18/12/2026</meta:creation-date>
 <meta:dc-date>20/12/2026</meta:dc-date>
 <meta:meta-userdefined meta:name="license" meta:value="CC-0"/>
 <meta:meta-userdefined meta:name="website" meta:value="https://github.com/soupfly/muscaria"/>
</meta:meta>
"""


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    folder = Path(sys.argv[1])
    sources = {"3": zipfile.ZipFile(folder / "Krita_3_Default_Resources.bundle"),
               "4": zipfile.ZipFile(folder / "Krita_4_Default_Resources.bundle")}
    names = [b[0] for b in BRUSHES]
    dupes = {n for n in names if names.count(n) > 1}
    if dupes:
        sys.exit("brush names used twice: %s" % ", ".join(sorted(dupes)))
    entries, tips, own = [], {}, set()
    for name, base, size, style, category, extra in BRUSHES:
        assert category in CATEGORIES, category
        which, preset = base.split(":", 1)
        src = sources[which]
        xml = read_kpp(src.read("paintoppresets/%s.kpp" % preset))["preset"]
        head = re.search(r"<Preset [^>]*>", xml).group(0)
        xml = xml.replace(head, re.sub(r' name="[^"]*"', ' name="%s"' % name, head), 1)
        extra = dict(extra)
        tip = extra.pop("tip", None)
        if tip:
            bd = get_param(xml, "brush_definition")
            bd = re.sub(r'filename="[^"]*"', 'filename="%s"' % tip, bd, count=1)
            bd = re.sub(r'type="\w+_brush"', 'type="png_brush"', bd, count=1)
            xml = set_param(xml, "brush_definition", bd)
            xml = set_param(xml, "requiredBrushFile", tip)
            xml = set_param(xml, "requiredBrushFilesList", tip)
            own.add(tip)
        xml = fix_pattern_path(resize(xml, size))
        for k, v in extra.items():
            if k == "spacing":  # an attribute of the brush tip, not a param
                bd = re.sub(r' spacing="[\d.]+"', ' spacing="%s"' % v, get_param(xml, "brush_definition"), count=1)
                xml = set_param(xml, "brush_definition", bd)
            else:
                xml = set_param(xml, k, v)
        for t in filter(None, (get_param(xml, "requiredBrushFilesList") or "").split(";")):
            if t not in own:
                tips.setdefault(t, which)
        colour = COLOURS[category] or NAVY
        fname = "paintoppresets/Muscaria_%s.kpp" % re.sub(r"[^A-Za-z0-9-]+", "_", name)
        entries.append(("paintoppresets", fname, write_kpp(thumbnail(style, colour), xml),
                        [TAG, "%s: %s" % (TAG, category)]))
    for t, which in sorted(tips.items()):
        for w in (which, "4", "3"):
            if "brushes/" + t in sources[w].namelist():
                entries.append(("brushes", "brushes/" + t, sources[w].read("brushes/" + t), None))
                break
        else:
            print("note: tip %s is not in the source bundles" % t)
    for t in sorted(own):
        buf = io.BytesIO()
        TIPS[t]().save(buf, "PNG")
        entries.append(("brushes", "brushes/" + t, buf.getvalue(), None))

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
    print("wrote %s: %d brushes, %d brush tips (%d our own)"
          % (OUT.relative_to(ROOT), len(BRUSHES), len(tips) + len(own), len(own)))
    for c in CATEGORIES:
        print("  %-13s %d" % (c, sum(1 for b in BRUSHES if b[4] == c)))

    # A contact sheet of the thumbnails, to look at.
    presets = [e for e in entries if e[0] == "paintoppresets"]
    cols = 12
    sheet = Image.new("RGB", (cols * 110, (len(presets) + cols - 1) // cols * 110), (60, 60, 60))
    for i, (_, path, data, _) in enumerate(presets):
        sheet.paste(Image.open(io.BytesIO(data)).resize((100, 100)), (5 + 110 * (i % cols), 5 + 110 * (i // cols)))
    return sheet


if __name__ == "__main__":
    sheet = main()
    if len(sys.argv) == 3:
        sheet.save(sys.argv[2])
