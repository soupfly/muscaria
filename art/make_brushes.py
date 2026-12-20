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
              "Comic", "Outlines", "Patterns", "Stamps", "Blur & Erase"]
COLOURS = {"Pencils": (70, 70, 84), "Inks": NAVY, "Markers": GOLD, "Airbrush": PINK,
           "Watercolour": TEAL, "Paint": RED, "Pastels": (150, 110, 190), "Comic": (20, 20, 24),
           "Outlines": (150, 175, 215),
           "Patterns": (60, 130, 90), "Stamps": (200, 120, 40), "Blur & Erase": None}

def outline(diameter, mode, width, colour="#000000", pressure=True):
    return {"diameter": str(diameter), "MuscariaOutline/Mode": str(mode),
            "MuscariaOutline/Width": str(width), "MuscariaOutline/Color": colour,
            "PressureSize": "true" if pressure else "false", "spacing": "0.05"}


# name, source preset ("3:" Krita 3's default bundle, "4:" Krita 4's), size, thumbnail
# style, category, extra params.
# size: a diameter in pixels for round tips or a scale for picture tips; None keeps it.
# extra: params to set; "spacing" is the tip's spacing, "tip" one of our own tips (TIPS).
# Sizes suit a phone canvas, and nothing needs pen tilt, which a finger hasn't got.
# Sizes were checked on a Galaxy A15: a 0.6 s swipe finishes drawing within 0.1 s of the
# finger stopping (the hatching engine slows down as it grows, so it is kept small).
# Option settings for brushes made from our own tips (7d).
DRAW_ANGLE = ('<!DOCTYPE params> <params fanCornersStep="30" fanCornersEnabled="0" lockedAngleMode="0" '
              'angleOffset="0" id="drawingangle"> <curve>0,0;1,1;</curve> </params> ')
FUZZY = '<!DOCTYPE params> <params id="fuzzy"> <curve>0,0;1,1;</curve> </params> '
FUZZY_SIZE = '<!DOCTYPE params> <params id="fuzzy"> <curve>0,0.5;1,1;</curve> </params> '
EVEN = {"PressureSize": "false", "PressureOpacity": "false", "PressureScatter": "false"}
# A strip: one repeat of the pattern per dab, turned along the stroke, end to end.
STRIP = dict(EVEN, PressureRotation="true", RotationSensor=DRAW_ANGLE, RotationValue="1",
             RotationUseCurve="true")
# Stamps: scattered, each a random size and angle.
STAMP = dict(EVEN, PressureRotation="true", RotationSensor=FUZZY, RotationValue="1",
             RotationUseCurve="true", PressureSize="true", SizeSensor=FUZZY_SIZE,
             SizeUseSameCurve="true", PressureScatter="true", ScatterSensor=FUZZY,
             ScatterValue="1", **{"Scattering/AxisX": "true", "Scattering/AxisY": "true"})
UPRIGHT = dict(STAMP, PressureRotation="false", ScatterValue="0.4",
               **{"Scattering/AxisX": "true", "Scattering/AxisY": "false"})


def own(tip, spacing, scale, options):
    """Extra params for a brush with one of our own tips (TIPS)."""
    return dict(options, tip=tip, spacing=str(spacing), tipscale=str(scale))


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
    # -- Outline brushes (5): body and outline in one stroke, Krita's quick brush with
    #    our outline mode (build/overlay/plugins/paintops/roundmarker). The body takes the
    #    current colour; the outline its own (black or white, or set on the brush's page).
    ("Outline Pen", "3:Quick_circle_big", None, "outline", "Outlines", outline(24, 1, 0.2)),
    ("Thick Outline", "3:Quick_circle_big", None, "outline", "Outlines", outline(40, 1, 0.35)),
    ("White Outline", "3:Quick_circle_big", None, "outline_white", "Outlines", outline(30, 1, 0.25, "#ffffff")),
    ("Even Outline", "3:Quick_circle_big", None, "outline_even", "Outlines", outline(24, 1, 0.2, pressure=False)),
    ("Only Outline", "3:Quick_circle_big", None, "outline_only", "Outlines", outline(24, 2, 0.15)),
    # -- Pattern brushes (13): our own strips along the stroke, then Krita's textures
    ("Chain", "4:b)_Basic-6_Details", None, "strip", "Patterns", own("muscaria_chain.png", 1, 0.5, STRIP)),
    ("Lace", "4:b)_Basic-6_Details", None, "strip", "Patterns", own("muscaria_lace.png", 1, 0.5, STRIP)),
    ("Rope", "4:b)_Basic-6_Details", None, "strip", "Patterns", own("muscaria_rope.png", 1, 0.6, STRIP)),
    ("Stitches", "4:b)_Basic-6_Details", None, "strip", "Patterns", own("muscaria_stitch.png", 1, 0.6, STRIP)),
    ("Cross Stitch", "4:b)_Basic-6_Details", None, "strip", "Patterns", own("muscaria_cross_stitch.png", 1, 0.5, STRIP)),
    ("Fur", "4:b)_Basic-6_Details", None, "strip", "Patterns",
     own("muscaria_fur.png", 0.25, 0.4, dict(STRIP, PressureScatter="true", ScatterSensor=FUZZY,
                                             ScatterValue="0.3", **{"Scattering/AxisX": "false",
                                                                     "Scattering/AxisY": "true"}))),
    ("Hair Strands", "4:y)_Texture_Hair", None, "dots", "Patterns", {}),
    ("Wood Grain", "4:y)_Texture_Wood_Fiber", None, "dots", "Patterns", {}),
    ("Scales", "4:y)_Texture_Reptile", 80, "dots", "Patterns", {}),
    ("Pointillism", "4:v)_Texture_Pointillism", 80, "dots", "Patterns", {}),
    ("Impressionism", "4:v)_Texture_Impressionism", 0.2, "dots", "Patterns", {}),
    ("Splatter", "4:y)_Texture_Splat", None, "dots", "Patterns", {}),
    ("Spray Paint", "4:y)_Texture_Spray", None, "dots", "Patterns", {}),
    # -- Stamps (13): our own, then Krita's. Mono tips take the current colour; Flowers and
    # Leaves keep their own colours.
    ("Stars", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_star.png", 1.2, 0.35, STAMP)),
    ("Sparkles", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_sparkle.png", 1.2, 0.35, STAMP)),
    ("Hearts", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_heart.png", 1.2, 0.35, STAMP)),
    ("Bubbles", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_bubble.png", 1.1, 0.35, STAMP)),
    ("Snowflakes", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_snowflake.png", 1.3, 0.35, STAMP)),
    ("Clouds", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_cloud.png", 0.5, 0.6, STAMP)),
    ("Flowers", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_flower.png", 1.2, 0.35, STAMP)),
    ("Leaves", "4:z)_Stamp_Sparkles", None, "stamp", "Stamps", own("muscaria_leaf.png", 0.8, 0.35, STAMP)),
    ("Grass", "4:b)_Basic-6_Details", None, "stamp", "Stamps", own("muscaria_grass.png", 0.35, 0.6, UPRIGHT)),
    ("Herbs", "4:z)_Stamp_Herbals", None, "dots", "Stamps", {}),
    ("Trees", "4:z)_Stamp_Stylised_Tree", None, "dots", "Stamps", {}),
    ("Starfield", "4:y)_Texture_Starfield", None, "dots", "Stamps", {}),
    ("Bokeh", "4:z)_Stamp_Bokeh", None, "dots", "Stamps", {}),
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


SS = 4  # tips are drawn this many times bigger, then made smaller for smooth edges


def canvas(w, h):
    im = Image.new("L", (w * SS, h * SS), 255)
    return im, ImageDraw.Draw(im)


def done(im):
    return im.resize((im.width // SS, im.height // SS), Image.LANCZOS)


def tip_chain():
    """One face-on ring and two half side links: end to end they make a chain."""
    w, h = 200, 80
    im, d = canvas(w, h)
    k = SS
    d.ellipse((54 * k, 8 * k, 146 * k, 72 * k), outline=0, width=13 * k)
    for x0, x1 in ((-60, 62), (138, 260)):  # the side link, split across the repeat
        d.rounded_rectangle((x0 * k, 30 * k, x1 * k, 50 * k), radius=10 * k, fill=0)
        d.rounded_rectangle((x0 * k + 14 * k, 37 * k, x1 * k - 14 * k, 43 * k), radius=3 * k, fill=200)
    return done(im)


def tip_lace():
    """A scalloped lace edge with eyelets."""
    w, h = 120, 90
    im, d = canvas(w, h)
    k = SS
    d.rectangle((0, 6 * k, w * k, 13 * k), fill=0)
    d.arc((4 * k, -40 * k, 116 * k, 84 * k), 0, 180, fill=0, width=6 * k)
    d.arc((22 * k, -20 * k, 98 * k, 62 * k), 0, 180, fill=0, width=4 * k)
    for cx, cy in ((60, 52), (36, 38), (84, 38)):
        d.ellipse(((cx - 6) * k, (cy - 6) * k, (cx + 6) * k, (cy + 6) * k), outline=0, width=3 * k)
    for x in range(10, 120, 20):
        d.ellipse(((x - 3) * k, 20 * k, (x + 3) * k, 26 * k), fill=0)
    return done(im)


def tip_rope():
    """Twisted strands, shaded by opacity."""
    w, h = 60, 40
    im, d = canvas(w, h)
    k = SS
    for off in (-60, 0, 60):
        pts = [((off + 10) * k, 40 * k), ((off + 40) * k, 0), ((off + 70) * k, 0), ((off + 40) * k, 40 * k)]
        d.polygon(pts, fill=110)
        d.line([pts[0], pts[1]], fill=0, width=4 * k)
        d.line([pts[3], pts[2]], fill=0, width=4 * k)
        d.line([((off + 30) * k, 34 * k), ((off + 52) * k, 6 * k)], fill=40, width=2 * k)
    d.line((0, 1 * k, w * k, 1 * k), fill=0, width=3 * k)
    d.line((0, 39 * k, w * k, 39 * k), fill=0, width=3 * k)
    return done(im)


def tip_stitch():
    w, h = 48, 12
    im, d = canvas(w, h)
    k = SS
    d.rounded_rectangle((8 * k, 3 * k, 36 * k, 9 * k), radius=3 * k, fill=0)
    return done(im)


def tip_cross_stitch():
    w, h = 40, 40
    im, d = canvas(w, h)
    k = SS
    d.line((8 * k, 8 * k, 32 * k, 32 * k), fill=0, width=6 * k)
    d.line((32 * k, 8 * k, 8 * k, 32 * k), fill=0, width=6 * k)
    return done(im)


def tip_fur():
    """A few thin hairs lying along the stroke."""
    w, h = 120, 40
    im, d = canvas(w, h)
    k = SS
    rnd = random.Random(11)
    for i in range(9):
        y = rnd.uniform(6, 34)
        x0 = rnd.uniform(0, 30)
        x1 = x0 + rnd.uniform(60, 90)
        bend = rnd.uniform(-6, 6)
        pts = [(x0 + (x1 - x0) * t, y + bend * math.sin(math.pi * t)) for t in (j / 20 for j in range(21))]
        for j in range(20):
            wid = max(1, int(3.2 * k * (1 - j / 20)))
            d.line(((pts[j][0]) * k, pts[j][1] * k, pts[j + 1][0] * k, pts[j + 1][1] * k), fill=0, width=wid)
    return done(im)


def star_points(cx, cy, r0, r1, n, rot=-math.pi / 2):
    return [(cx + (r1 if i % 2 == 0 else r0) * math.cos(rot + math.pi * i / n),
             cy + (r1 if i % 2 == 0 else r0) * math.sin(rot + math.pi * i / n)) for i in range(2 * n)]


def tip_star():
    im, d = canvas(200, 200)
    d.polygon(star_points(100 * SS, 104 * SS, 38 * SS, 96 * SS, 5), fill=0)
    return done(im)


def tip_sparkle():
    """A four-point twinkle with four short rays between the points."""
    im, d = canvas(200, 200)
    k = SS
    d.polygon(star_points(100 * k, 100 * k, 14 * k, 96 * k, 4), fill=0)
    d.polygon(star_points(100 * k, 100 * k, 10 * k, 44 * k, 4, rot=-math.pi / 4), fill=0)
    return done(im)


def tip_heart():
    im, d = canvas(200, 200)
    k = SS
    pts = []
    for i in range(200):
        t = 2 * math.pi * i / 200
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((100 * k + x * 5.6 * k, 96 * k - y * 5.6 * k))
    d.polygon(pts, fill=0)
    return done(im)


def tip_bubble():
    im, d = canvas(200, 200)
    k = SS
    d.ellipse((8 * k, 8 * k, 192 * k, 192 * k), outline=0, width=9 * k)
    d.arc((34 * k, 34 * k, 166 * k, 166 * k), 200, 250, fill=0, width=12 * k)
    d.ellipse((128 * k, 52 * k, 144 * k, 68 * k), fill=0)
    return done(im)


def tip_snowflake():
    im, d = canvas(200, 200)
    k = SS
    c = 100 * k
    for i in range(6):
        a = math.pi / 3 * i
        ca, sa = math.cos(a), math.sin(a)
        d.line((c, c, c + 92 * k * ca, c + 92 * k * sa), fill=0, width=9 * k)
        for r, ln in ((48, 26), (72, 18)):
            bx, by = c + r * k * ca, c + r * k * sa
            for side in (-1, 1):
                b = a + side * math.pi / 4
                d.line((bx, by, bx + ln * k * math.cos(b), by + ln * k * math.sin(b)), fill=0, width=7 * k)
    d.ellipse((c - 12 * k, c - 12 * k, c + 12 * k, c + 12 * k), fill=0)
    return done(im)


def tip_cloud():
    """A soft puffy cloud."""
    im, d = canvas(240, 160)
    k = SS
    for cx, cy, r in ((70, 96, 42), (112, 70, 54), (160, 88, 46), (196, 108, 30), (40, 116, 26), (118, 112, 40)):
        d.ellipse(((cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k), fill=0)
    return done(im).filter(ImageFilter.GaussianBlur(4))


def tip_grass():
    """Blades growing up from the middle line, so the stroke is the ground."""
    w, h = 120, 160
    im, d = canvas(w, h)
    k = SS
    rnd = random.Random(4)
    for i in range(9):
        x = rnd.uniform(14, 106)
        top = rnd.uniform(4, 40)
        lean = rnd.uniform(-22, 22)
        base_w = rnd.uniform(5, 9)
        d.polygon([((x - base_w) * k, 82 * k), ((x + base_w) * k, 82 * k),
                   ((x + lean) * k, top * k)], fill=0)
    return done(im)


def colour_tip(w, h, draw):
    big = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    draw(ImageDraw.Draw(big), SS)
    return big.resize((w, h), Image.LANCZOS)


def tip_flower():
    def draw(d, k):
        for i in range(5):
            a = 2 * math.pi * i / 5 - math.pi / 2
            cx, cy = 100 + 50 * math.cos(a), 100 + 50 * math.sin(a)
            d.ellipse(((cx - 44) * k, (cy - 44) * k, (cx + 44) * k, (cy + 44) * k),
                      fill=(244, 150, 180, 255), outline=(196, 80, 120, 255), width=4 * k)
        d.ellipse((72 * k, 72 * k, 128 * k, 128 * k), fill=(250, 204, 60, 255),
                  outline=(214, 150, 30, 255), width=4 * k)
    return colour_tip(200, 200, draw)


def tip_leaf():
    def draw(d, k):
        pts = []
        for i in range(41):
            t = i / 40
            pts.append(((16 + 168 * t) * k, (100 - 60 * math.sin(math.pi * t) ** 0.8) * k))
        for i in range(41):
            t = 1 - i / 40
            pts.append(((16 + 168 * t) * k, (100 + 60 * math.sin(math.pi * t) ** 0.8) * k))
        d.polygon(pts, fill=(84, 160, 70, 255), outline=(40, 100, 40, 255))
        d.line((16 * k, 100 * k, 184 * k, 100 * k), fill=(40, 100, 40, 255), width=5 * k)
        for x in range(50, 170, 28):
            d.line((x * k, 100 * k, (x + 22) * k, 66 * k), fill=(40, 100, 40, 255), width=3 * k)
            d.line((x * k, 100 * k, (x + 22) * k, 134 * k), fill=(40, 100, 40, 255), width=3 * k)
    return colour_tip(200, 200, draw)


TIPS = {"muscaria_speed_line.png": tip_speed_line, "muscaria_flash.png": tip_flash,
        "muscaria_chain.png": tip_chain, "muscaria_lace.png": tip_lace,
        "muscaria_rope.png": tip_rope, "muscaria_stitch.png": tip_stitch,
        "muscaria_cross_stitch.png": tip_cross_stitch, "muscaria_fur.png": tip_fur,
        "muscaria_star.png": tip_star, "muscaria_sparkle.png": tip_sparkle,
        "muscaria_heart.png": tip_heart, "muscaria_bubble.png": tip_bubble,
        "muscaria_snowflake.png": tip_snowflake, "muscaria_cloud.png": tip_cloud,
        "muscaria_grass.png": tip_grass, "muscaria_flower.png": tip_flower,
        "muscaria_leaf.png": tip_leaf}
# Colour tips keep their own colours (an image stamp); the rest take the current colour.
COLOUR_TIPS = {"muscaria_flower.png", "muscaria_leaf.png"}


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


def thumbnail(style, colour, tip=None):
    im = Image.new("RGB", (200, 200), CREAM)
    if style in ("strip", "stamp") and tip:
        t = TIPS[tip]()
        rnd = random.Random(2)
        pts = stroke_points(60)
        for i, (x, y, _) in enumerate(pts[::3] if style == "strip" else pts[::7]):
            dab = t.resize((max(1, t.width * 40 // max(t.size)), max(1, t.height * 40 // max(t.size))))
            if style == "strip":
                j = min(i * 3 + 1, len(pts) - 1)
                ang = -math.degrees(math.atan2(pts[j][1] - pts[max(0, j - 2)][1], pts[j][0] - pts[max(0, j - 2)][0]))
                dab = dab.rotate(ang, expand=True, fillcolor=255 if dab.mode == "L" else (0, 0, 0, 0))
            else:
                dab = dab.rotate(rnd.uniform(0, 360), expand=True, fillcolor=255 if dab.mode == "L" else (0, 0, 0, 0))
                x += rnd.uniform(-12, 12); y += rnd.uniform(-12, 12)
            pos = (int(x - dab.width / 2), int(y - dab.height / 2))
            if dab.mode == "RGBA":
                im.paste(dab, pos, dab)
            else:
                im.paste(Image.new("RGB", dab.size, colour), pos, dab.point(lambda v: 255 - v))
        return im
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
    elif style.startswith("outline"):
        edge = (255, 255, 255) if style == "outline_white" else (20, 20, 24)
        if style == "outline_white":
            ImageDraw.Draw(im).rectangle((0, 0, 200, 200), fill=(70, 80, 100))
        even = style == "outline_even"
        draw_stroke(im, edge, 16, .95, 1, taper=not even)
        draw_stroke(im, CREAM if style == "outline_only" else colour, 11, .95, 1, taper=not even)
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
            scale = extra.pop("tipscale", None) or size or 1
            spacing = extra.pop("spacing", "0.1")
            size = None
            bd = ('<Brush type="png_brush" filename="%s" scale="%s" spacing="%s" useAutoSpacing="0" '
                  'autoSpacingCoeff="1" angle="0" BrushVersion="2" brushApplication="%d"/>'
                  % (tip, scale, spacing, 1 if tip in COLOUR_TIPS else 0))
            xml = set_param(xml, "brush_definition", bd)
            xml = set_param(xml, "requiredBrushFile", tip)
            xml = set_param(xml, "requiredBrushFilesList", tip)
            own.add(tip)
        xml = fix_pattern_path(resize(xml, size))
        for k, v in extra.items():
            if k == "spacing" and get_param(xml, "brush_definition"):  # an attribute of the brush tip, not a param
                bd = re.sub(r' spacing="[\d.]+"', ' spacing="%s"' % v, get_param(xml, "brush_definition"), count=1)
                xml = set_param(xml, "brush_definition", bd)
            else:
                xml = set_param(xml, k, v)
        for t in filter(None, (get_param(xml, "requiredBrushFilesList") or "").split(";")):
            if t not in own:
                tips.setdefault(t, which)
        colour = COLOURS[category] or NAVY
        fname = "paintoppresets/Muscaria_%s.kpp" % re.sub(r"[^A-Za-z0-9-]+", "_", name)
        entries.append(("paintoppresets", fname, write_kpp(thumbnail(style, colour, tip), xml),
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
