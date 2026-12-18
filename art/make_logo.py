#!/usr/bin/env python3
"""Draw the Muscaria logo and app icon as SVG (art/logo.svg, art/icon.svg).

Everything is plain shapes, including the lettering, so the files need no
fonts and look the same everywhere. Run: python3 art/make_logo.py
"""
from pathlib import Path

HERE = Path(__file__).resolve().parent
NAVY = "#1e3a56"
INK = "#17191d"
EYE = "#8e2b1d"
EYE_HI = "#d0633f"
WOOD = "#b9834a"
WOOD_DK = "#8a5a2b"
TEAL = "#2f8f8a"
CREAM = "#f6efe2"

# Stroke letters in a 1-high box, y down. (width, path)
LETTERS = {
    "M": (0.90, "M0,1 L0,0 L.45,.62 L.9,0 L.9,1"),
    "U": (0.76, "M0,0 L0,.6 C0,.86 .16,1 .38,1 C.6,1 .76,.86 .76,.6 L.76,0"),
    "S": (0.70, "M.66,.14 C.58,.04 .47,0 .35,0 C.16,0 .03,.1 .03,.26 C.03,.45 .22,.5 .36,.53 "
                "C.54,.57 .68,.63 .68,.77 C.68,.92 .54,1 .35,1 C.2,1 .08,.94 .01,.83"),
    "C": (0.76, "M.75,.17 C.67,.06 .55,0 .43,0 C.18,0 0,.22 0,.5 C0,.78 .18,1 .43,1 "
                "C.55,1 .67,.94 .75,.83"),
    "A": (0.86, "M0,1 L.43,0 L.86,1 M.15,.68 L.71,.68"),
    "R": (0.72, "M0,1 L0,0 L.36,0 C.58,0 .69,.12 .69,.28 C.69,.45 .57,.56 .36,.56 L0,.56 "
                "M.34,.56 L.72,1"),
    "I": (0.0, "M0,0 L0,1"),
    "O": (0.84, "M.42,0 C.18,0 0,.22 0,.5 C0,.78 .18,1 .42,1 C.66,1 .84,.78 .84,.5 "
                "C.84,.22 .66,0 .42,0 Z"),
    "P": (0.68, "M0,1 L0,0 L.34,0 C.56,0 .68,.13 .68,.29 C.68,.45 .56,.58 .34,.58 L0,.58"),
}


def scale_path(d, s, ox, oy):
    out, num = [], ""
    toks = d.replace(",", " ").split()
    i = 0
    res = []
    for t in toks:
        if t[0].isalpha():
            res.append(t[0])
            t = t[1:]
            if not t:
                continue
        res.append(t)
    # numbers come in x y pairs after each command
    xy = 0
    for t in res:
        if t.isalpha():
            out.append(t)
            xy = 0
        else:
            v = float(t)
            out.append(f"{(ox + v * s) if xy % 2 == 0 else (oy + v * s):.1f}")
            xy += 1
    return " ".join(out)


def word(text, cx, top, h, color, weight=0.2, gap=0.36):
    sw = h * weight
    widths = [LETTERS[c][0] * h for c in text]
    total = sum(widths) + gap * h * (len(text) - 1)
    x = cx - total / 2
    parts = []
    for c, w in zip(text, widths):
        parts.append(scale_path(LETTERS[c][1], h, x, top))
        x += w + gap * h
    return (f'<path d="{" ".join(parts)}" fill="none" stroke="{color}" stroke-width="{sw:.1f}" '
            f'stroke-linecap="round" stroke-linejoin="round"/>')


def eye(cx, cy, rx, ry, gid):
    return (f'<ellipse cx="{cx}" cy="{cy}" rx="{rx}" ry="{ry}" fill="url(#{gid})" stroke="{INK}" stroke-width="4"/>'
            f'<ellipse cx="{cx}" cy="{cy}" rx="{rx * .82:.1f}" ry="{ry * .82:.1f}" fill="url(#facets)" opacity=".35"/>'
            f'<ellipse cx="{cx - rx * .35:.1f}" cy="{cy - ry * .4:.1f}" rx="{rx * .22:.1f}" ry="{ry * .14:.1f}" '
            f'fill="#fff" opacity=".75" transform="rotate(-25 {cx - rx * .35:.1f} {cy - ry * .4:.1f})"/>')


def defs():
    return f"""<defs>
  <radialGradient id="eyeg" cx=".35" cy=".3" r=".8">
    <stop offset="0" stop-color="{EYE_HI}"/><stop offset=".55" stop-color="{EYE}"/><stop offset="1" stop-color="#4a140c"/>
  </radialGradient>
  <linearGradient id="wingg" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#ffffff" stop-opacity=".9"/><stop offset=".5" stop-color="#dfe9f2" stop-opacity=".7"/>
    <stop offset="1" stop-color="#f3e3f0" stop-opacity=".75"/>
  </linearGradient>
  <pattern id="facets" width="6" height="6" patternUnits="userSpaceOnUse">
    <circle cx="3" cy="3" r="1.1" fill="#2a0b06"/>
  </pattern>
  <radialGradient id="bodyg" cx=".4" cy=".35" r=".75">
    <stop offset="0" stop-color="#3a3e46"/><stop offset="1" stop-color="{INK}"/>
  </radialGradient>
</defs>"""


def outlined(d, w, color, ow=4):
    """A stroke with a black outline: an ink stroke under a coloured one."""
    return (f'<path d="{d}" fill="none" stroke="{INK}" stroke-width="{w + 2 * ow}" stroke-linecap="round" stroke-linejoin="round"/>'
            f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>')


def hairs(points, length=9):
    return "".join(f'<path d="M{x},{y} l{dx * length:.1f},{dy * length:.1f}" stroke="{INK}" stroke-width="2.5" stroke-linecap="round"/>'
                   for x, y, dx, dy in points)


def fly():
    """The fly painter, facing right, comic style with ink outlines."""
    OL = f'stroke="{INK}" stroke-width="4" stroke-linejoin="round"'
    VEIN = 'fill="none" stroke="#4a4f57" stroke-width="2.2" stroke-linecap="round"'
    s = []
    # wings (behind), with vein cells
    s.append(f'<path d="M392,232 C318,160 214,128 176,156 C146,180 196,238 300,254 C340,260 372,252 392,240 Z" fill="url(#wingg)" {OL}/>')
    s.append(f'<path d="M390,236 C320,196 250,170 186,160 M384,240 C318,226 250,216 196,206 M370,246 C320,246 270,240 228,232 '
             f'M306,192 L300,236 M262,178 L256,222 M224,168 L220,208 M340,214 L334,246" {VEIN}/>')
    s.append(f'<path d="M410,214 C392,150 404,74 440,64 C474,58 478,120 456,178 C446,202 430,216 414,222 Z" fill="url(#wingg)" {OL}/>')
    s.append(f'<path d="M414,214 C416,160 426,110 440,70 M424,206 C440,166 454,128 464,96 M418,170 C430,168 444,170 456,176 '
             f'M424,124 C436,120 450,122 462,130" {VEIN}/>')
    # back legs
    s.append(f'<path d="M402,420 L384,462 L356,476 M448,424 L462,462 L492,476" fill="none" stroke="{INK}" '
             f'stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    # abdomen with segments and hair
    s.append(f'<ellipse cx="362" cy="336" rx="86" ry="104" transform="rotate(-12 362 336)" fill="url(#bodyg)" {OL}/>')
    s.append('<path d="M290,292 C320,284 360,282 400,290 M282,336 C318,330 362,330 410,338 M290,380 C322,378 360,380 400,388 '
             'M308,418 C330,420 356,424 380,430" fill="none" stroke="#4b5059" stroke-width="3" stroke-linecap="round"/>')
    s.append(hairs([(282, 286, -.8, -.6), (274, 318, -1, -.2), (272, 352, -1, .2), (282, 392, -.9, .5), (302, 424, -.6, .8),
                    (330, 440, -.2, 1), (360, 442, .2, 1), (326, 236, -.3, -1), (300, 254, -.7, -.7)]))
    # thorax
    s.append(f'<ellipse cx="438" cy="258" rx="60" ry="56" fill="url(#bodyg)" {OL}/>')
    s.append(hairs([(404, 214, -.5, -.9), (424, 204, -.1, -1), (446, 202, .2, -1), (466, 210, .6, -.8)], 11))
    # palette arm + palette (left)
    s.append(f'<path d="M410,292 L356,318 L318,328" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append('<path d="M232,318 C236,290 296,280 336,292 C362,300 364,322 348,330 C336,336 340,350 330,358 '
             f'C300,378 228,360 232,318 Z M300,338 a10,8 0 1,0 0.1,0 Z" fill="#d9a066" fill-rule="evenodd" {OL}/>')
    for cx, cy, c in [(254, 316, "#e04b3a"), (276, 302, "#f2b632"), (306, 300, "#3c8d4f"),
                      (330, 310, TEAL), (252, 342, "#3b6fc4"), (276, 354, "#8d4fb8")]:
        s.append(f'<path d="M{cx - 9},{cy} q2,-8 9,-8 q9,1 9,7 q-1,8 -9,8 q-8,0 -9,-7 Z" fill="{c}"/>')
    # apron with paint splats
    s.append(f'<path d="M412,286 L476,282 C486,336 492,392 482,434 L404,442 C394,392 398,338 412,286 Z" fill="#fbf8f1" {OL}/>')
    s.append(f'<path d="M420,286 C430,262 460,258 470,284" fill="none" stroke="{INK}" stroke-width="4"/>')
    for cx, cy, r, c in [(424, 320, 7, "#e04b3a"), (458, 306, 6, "#3b6fc4"), (440, 352, 9, TEAL),
                         (468, 382, 7, "#f2b632"), (418, 398, 6, "#3c8d4f"), (452, 418, 6, "#8d4fb8"),
                         (470, 342, 4, "#e04b3a"), (430, 428, 5, "#e8862e"), (414, 360, 4, "#3b6fc4")]:
        s.append(f'<path d="M{cx - r},{cy} q0,-{r} {r},-{r} q{r * 1.2:.0f},0 {r},{r * .9:.0f} q-{r * .3:.0f},{r} -{r},{r} q-{r},0 -{r},-{r} Z" fill="{c}"/>')
    # front legs
    s.append(f'<path d="M424,438 L414,470 L388,482 M462,436 L478,468 L506,480" fill="none" stroke="{INK}" '
             f'stroke-width="10" stroke-linecap="round" stroke-linejoin="round"/>')
    # middle arm holding spare brushes
    s.append(f'<path d="M470,300 L506,330 L496,352" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    for x2, y2, c in [(470, 392, WOOD), (484, 398, "#c46a3a"), (502, 396, WOOD_DK)]:
        s.append(outlined(f"M{x2 + 24},{y2 - 60} L{x2},{y2}", 4, c, 2))
    # painting arm + brush (to the canvas)
    s.append(f'<path d="M476,262 L540,250 L598,236" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append(outlined("M586,244 L654,218", 6, WOOD, 2.5))
    s.append(f'<path d="M652,219 L664,213 L676,210 L668,220 Z" fill="#cfd3d8" stroke="{INK}" stroke-width="2.5"/>')
    s.append(f'<path d="M674,209 q8,0 10,4 q-6,4 -10,4 Z" fill="#2d7f9a" stroke="{INK}" stroke-width="2"/>')
    # head, eyes, proboscis
    s.append(f'<ellipse cx="512" cy="212" rx="50" ry="46" fill="url(#bodyg)" {OL}/>')
    s.append(eye(494, 192, 40, 42, "eyeg"))
    s.append(eye(546, 194, 30, 38, "eyeg"))
    s.append(outlined("M520,236 C528,252 532,266 528,278", 12, "#6b4a3a", 3))
    s.append(f'<path d="M514,280 C516,272 540,270 544,280 C542,292 516,294 514,280 Z" fill="#7d5644" stroke="{INK}" stroke-width="3"/>')
    s.append(hairs([(468, 206, -1, -.7), (472, 186, -1, -.9), (482, 164, -.5, -1), (510, 158, 0, -1), (540, 160, .5, -1),
                    (566, 176, 1, -.6)], 11))
    return "\n".join(s)


def easel():
    s = []
    s.append(outlined("M700,128 L644,482", 11, WOOD))
    s.append(outlined("M716,128 L780,482", 11, WOOD))
    s.append(outlined("M708,140 L710,468", 8, WOOD_DK))
    s.append(outlined("M652,420 L772,420", 9, WOOD))
    s.append(f'<rect x="700" y="110" width="16" height="32" rx="4" fill="{WOOD_DK}" stroke="{INK}" stroke-width="3.5"/>')
    # canvas, with its side showing
    s.append(f'<path d="M794,160 L808,170 L808,394 L794,384 Z" fill="#d6cfc1" stroke="{INK}" stroke-width="3.5" stroke-linejoin="round"/>')
    s.append(f'<rect x="618" y="156" width="176" height="228" rx="3" fill="#fdfbf6" stroke="{INK}" stroke-width="4"/>')
    s.append(outlined("M612,392 L806,392", 10, WOOD_DK, 3.5))
    # the painted soup can: teal top, gold label, a bowl of soup
    cx, top, bot, rx = 706, 198, 350, 50
    BLUE, BLUE_DK, GOLD = "#2d7f9a", "#1d5d73", "#e9b43c"
    s.append(f'<path d="M{cx - rx},{top} L{cx - rx},{bot} C{cx - rx},{bot + 16} {cx + rx},{bot + 16} {cx + rx},{bot} L{cx + rx},{top} Z" fill="{GOLD}"/>')
    s.append(f'<path d="M{cx - rx},{top} L{cx - rx},258 C{cx - 20},268 {cx + 20},268 {cx + rx},258 L{cx + rx},{top} Z" fill="{BLUE}"/>')
    s.append(f'<path d="M{cx + 22},{top + 6} L{cx + 22},262 M{cx + 34},{top + 4} L{cx + 34},259" stroke="{BLUE_DK}" stroke-width="4" opacity=".6"/>')
    s.append(f'<path d="M{cx - 38},{top + 10} L{cx - 38},250" stroke="#ffffff" stroke-width="5" opacity=".35" stroke-linecap="round"/>')
    s.append(f'<path d="M{cx - rx},{bot - 8} C{cx - 20},{bot + 4} {cx + 20},{bot + 4} {cx + rx},{bot - 8}" fill="none" stroke="{BLUE}" stroke-width="5"/>')
    s.append(f'<path d="M{cx - rx},{top} L{cx - rx},{bot} C{cx - rx},{bot + 16} {cx + rx},{bot + 16} {cx + rx},{bot} L{cx + rx},{top}" fill="none" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>')
    s.append(f'<ellipse cx="{cx}" cy="{top}" rx="{rx}" ry="11" fill="#c9ccd1" stroke="{INK}" stroke-width="4"/>')
    s.append(f'<ellipse cx="{cx}" cy="{top}" rx="38" ry="7" fill="none" stroke="#8d939b" stroke-width="2.5"/>')
    # bowl of soup
    s.append(f'<ellipse cx="{cx}" cy="278" rx="22" ry="6" fill="#e8862e" stroke="{INK}" stroke-width="2.5"/>')
    s.append(f'<path d="M{cx - 22},278 C{cx - 20},296 {cx + 20},296 {cx + 22},278" fill="#6b4a3a" stroke="{INK}" stroke-width="2.5"/>')
    s.append(word("SOUP", cx, 306, 19, NAVY, weight=0.25, gap=0.32))
    return "\n".join(s)


def logo():
    body = [defs(),
            '<ellipse cx="430" cy="484" rx="130" ry="12" fill="#d8cdb8" opacity=".7"/>',
            '<ellipse cx="712" cy="484" rx="96" ry="11" fill="#d8cdb8" opacity=".7"/>',
            easel(), fly(),
            word("MUSCARIA", 490, 530, 84, NAVY, weight=0.22)]
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="120 40 740 600" width="740" height="600">\n'
            '<title>Muscaria</title>\n' + "\n".join(body) + "\n</svg>\n")


def icon():
    """Square app icon: the fly's face with a brush, on cream."""
    s = [defs()]
    s.append(f'<rect width="512" height="512" rx="112" fill="{CREAM}"/>')
    # wings
    s.append('<path d="M206,214 C140,150 64,150 58,196 C54,236 130,258 206,240 Z" fill="url(#wingg)" stroke="#6d7684" stroke-width="5"/>')
    s.append('<path d="M306,214 C372,150 448,150 454,196 C458,236 382,258 306,240 Z" fill="url(#wingg)" stroke="#6d7684" stroke-width="5"/>')
    s.append('<path d="M200,228 C150,206 110,196 76,196 M312,228 C362,206 402,196 436,196" fill="none" stroke="#8a93a0" stroke-width="3"/>')
    # head and eyes
    s.append(f'<ellipse cx="256" cy="292" rx="122" ry="114" fill="url(#bodyg)"/>')
    s.append(eye(196, 248, 76, 82, "eyeg"))
    s.append(eye(316, 248, 76, 82, "eyeg"))
    s.append(f'<path d="M256,330 L256,390" stroke="{INK}" stroke-width="22" stroke-linecap="round"/>')
    s.append(f'<ellipse cx="256" cy="398" rx="30" ry="16" fill="#2c2f35"/>')
    s.append(f'<path d="M228,164 C220,126 200,104 176,96 M284,164 C292,126 312,104 336,96" fill="none" stroke="{INK}" stroke-width="10" stroke-linecap="round"/>')
    # brush with a teal stroke
    s.append(f'<path d="M92,430 C150,410 214,444 284,468" fill="none" stroke="{TEAL}" stroke-width="22" stroke-linecap="round"/>')
    s.append(f'<line x1="456" y1="324" x2="330" y2="436" stroke="{WOOD}" stroke-width="20" stroke-linecap="round"/>')
    s.append('<path d="M334,432 L306,456 L292,470 L318,462 L344,442 Z" fill="#cfd3d8" stroke="#8b9097" stroke-width="3"/>')
    s.append(f'<path d="M296,466 q-18,10 -30,6 q8,-14 22,-16 Z" fill="{TEAL}"/>')
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">\n'
            '<title>Muscaria</title>\n' + "\n".join(s) + "\n</svg>\n")


if __name__ == "__main__":
    (HERE / "logo.svg").write_text(logo())
    (HERE / "icon.svg").write_text(icon())
    print("wrote", HERE / "logo.svg", "and", HERE / "icon.svg")
