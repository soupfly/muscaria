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
  <radialGradient id="bodyg" cx=".4" cy=".35" r=".75">
    <stop offset="0" stop-color="#3a3e46"/><stop offset="1" stop-color="{INK}"/>
  </radialGradient>
</defs>"""


def fly():
    """The fly painter, facing right, about 380 wide, origin at the scene's top left."""
    s = []
    # wings (behind)
    s.append(f'<path d="M392,232 C318,160 214,128 176,156 C146,180 196,238 300,254 C340,260 372,252 392,240 Z" '
             f'fill="url(#wingg)" stroke="#6d7684" stroke-width="3"/>')
    s.append('<path d="M386,236 C320,200 250,180 196,168 M360,246 C300,236 250,224 210,206 M330,224 C300,196 270,178 236,164" '
             'fill="none" stroke="#8a93a0" stroke-width="2"/>')
    s.append(f'<path d="M410,214 C392,150 404,74 440,64 C474,58 478,120 456,178 C446,202 430,216 414,222 Z" '
             f'fill="url(#wingg)" stroke="#6d7684" stroke-width="3"/>')
    s.append('<path d="M414,214 C420,160 428,110 440,72 M428,200 C446,160 458,124 462,94" '
             'fill="none" stroke="#8a93a0" stroke-width="2"/>')
    # legs (back pair)
    s.append(f'<path d="M402,420 L384,462 L356,476 M448,424 L462,462 L492,476" fill="none" stroke="{INK}" '
             f'stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    # abdomen + thorax
    s.append(f'<ellipse cx="362" cy="336" rx="86" ry="104" transform="rotate(-12 362 336)" fill="url(#bodyg)"/>')
    s.append(f'<path d="M300,300 q-6,-6 -12,-3 M296,350 q-8,-2 -12,4 M320,410 q-4,8 -10,10 M410,270 q4,-8 10,-8" '
             f'stroke="{INK}" stroke-width="3" fill="none"/>')
    s.append(f'<ellipse cx="438" cy="258" rx="60" ry="56" fill="url(#bodyg)"/>')
    # palette arm + palette (left)
    s.append(f'<path d="M410,292 L356,318 L318,328" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append('<path d="M232,318 C236,290 296,280 336,292 C362,300 364,322 348,330 C336,336 340,350 330,358 '
             'C300,378 228,360 232,318 Z M300,338 a10,8 0 1,0 0.1,0 Z" fill="#d9a066" fill-rule="evenodd" stroke="#7a4f24" stroke-width="3"/>')
    for cx, cy, c in [(254, 316, "#e04b3a"), (276, 302, "#f2b632"), (306, 300, "#3c8d4f"),
                      (330, 310, TEAL), (252, 342, "#3b6fc4"), (276, 354, "#8d4fb8")]:
        s.append(f'<ellipse cx="{cx}" cy="{cy}" rx="10" ry="8" fill="{c}"/>')
    # apron with paint spots
    s.append('<path d="M412,286 L476,282 C486,336 492,392 482,434 L404,442 C394,392 398,338 412,286 Z" '
             'fill="#fbf8f1" stroke="#c8bfae" stroke-width="3"/>')
    s.append('<path d="M420,286 C430,262 460,258 470,284" fill="none" stroke="#c8bfae" stroke-width="4"/>')
    for cx, cy, r, c in [(424, 320, 7, "#e04b3a"), (458, 306, 6, "#3b6fc4"), (440, 352, 9, TEAL),
                         (468, 382, 7, "#f2b632"), (418, 398, 6, "#3c8d4f"), (452, 418, 5, "#8d4fb8"),
                         (470, 342, 4, "#e04b3a"), (430, 428, 4, "#3b6fc4")]:
        s.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{c}" opacity=".85"/>')
    # front legs
    s.append(f'<path d="M424,438 L414,470 L388,482 M462,436 L478,468 L506,480" fill="none" stroke="{INK}" '
             f'stroke-width="10" stroke-linecap="round" stroke-linejoin="round"/>')
    # middle arm holding spare brushes
    s.append(f'<path d="M470,300 L506,330 L496,352" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    for x2, y2, c in [(470, 392, WOOD), (484, 398, "#c46a3a"), (502, 396, WOOD_DK)]:
        s.append(f'<line x1="{x2 + 24}" y1="{y2 - 60}" x2="{x2}" y2="{y2}" stroke="{c}" stroke-width="5" stroke-linecap="round"/>')
    # painting arm + brush (to the canvas)
    s.append(f'<path d="M476,262 L540,250 L598,236" fill="none" stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append(f'<line x1="586" y1="244" x2="654" y2="218" stroke="{WOOD}" stroke-width="7" stroke-linecap="round"/>')
    s.append('<path d="M652,219 L664,213 L676,210 L668,220 Z" fill="#cfd3d8" stroke="#8b9097" stroke-width="2"/>')
    s.append(f'<path d="M674,209 q8,0 10,4 q-6,4 -10,4 Z" fill="{TEAL}"/>')
    # head
    s.append(f'<ellipse cx="512" cy="212" rx="50" ry="46" fill="url(#bodyg)"/>')
    s.append(eye(494, 192, 40, 42, "eyeg"))
    s.append(eye(546, 194, 30, 38, "eyeg"))
    s.append(f'<path d="M520,236 C528,252 532,266 528,280" fill="none" stroke="{INK}" stroke-width="10" stroke-linecap="round"/>')
    s.append(f'<ellipse cx="530" cy="284" rx="12" ry="8" fill="#2c2f35"/>')
    # bristles
    s.append(f'<path d="M468,206 l-10,-8 M472,190 l-10,-10 M482,168 l-6,-12 M510,166 l0,-12 M540,170 l6,-12" '
             f'stroke="{INK}" stroke-width="3" stroke-linecap="round"/>')
    return "\n".join(s)


def easel():
    s = []
    s.append(f'<path d="M700,128 L644,482 M716,128 L780,482" stroke="{WOOD}" stroke-width="12" stroke-linecap="round"/>')
    s.append(f'<path d="M708,140 L710,468" stroke="{WOOD_DK}" stroke-width="9" stroke-linecap="round"/>')
    s.append(f'<path d="M652,420 L772,420" stroke="{WOOD}" stroke-width="10" stroke-linecap="round"/>')
    s.append(f'<rect x="700" y="112" width="16" height="30" rx="4" fill="{WOOD_DK}"/>')
    # canvas
    s.append('<rect x="626" y="162" width="176" height="228" rx="4" fill="#d9d4ca"/>')
    s.append('<rect x="618" y="156" width="176" height="228" rx="4" fill="#ffffff" stroke="#b7b0a3" stroke-width="3"/>')
    s.append(f'<rect x="610" y="384" width="194" height="14" rx="4" fill="{WOOD_DK}"/>')
    # our own soup can: cream label, teal band, fly badge
    cx = 706
    s.append(f'<path d="M{cx - 50},196 L{cx - 50},344 C{cx - 50},360 {cx + 50},360 {cx + 50},344 L{cx + 50},196 Z" fill="{CREAM}" stroke="#6f6a60" stroke-width="3"/>')
    s.append(f'<ellipse cx="{cx}" cy="196" rx="50" ry="11" fill="#c9ccd1" stroke="#6f6a60" stroke-width="3"/>')
    s.append(f'<ellipse cx="{cx}" cy="196" rx="38" ry="7" fill="none" stroke="#9aa0a8" stroke-width="2"/>')
    s.append(f'<path d="M{cx - 50},212 C{cx - 20},220 {cx + 20},220 {cx + 50},212 L{cx + 50},262 C{cx + 20},270 {cx - 20},270 {cx - 50},262 Z" fill="{TEAL}"/>')
    s.append(f'<path d="M{cx - 50},252 C{cx - 20},260 {cx + 20},260 {cx + 50},252" fill="none" stroke="{CREAM}" stroke-width="3"/>')
    # badge with a tiny fly
    s.append(f'<circle cx="{cx}" cy="236" r="15" fill="{CREAM}" stroke="#1e5f5b" stroke-width="2"/>')
    s.append(f'<ellipse cx="{cx - 6}" cy="230" rx="7" ry="4" fill="#cfe0ea" transform="rotate(25 {cx - 6} 230)"/>')
    s.append(f'<ellipse cx="{cx + 6}" cy="230" rx="7" ry="4" fill="#cfe0ea" transform="rotate(-25 {cx + 6} 230)"/>')
    s.append(f'<ellipse cx="{cx}" cy="240" rx="5" ry="7" fill="{INK}"/>')
    s.append(f'<circle cx="{cx - 3}" cy="233" r="2.5" fill="{EYE}"/><circle cx="{cx + 3}" cy="233" r="2.5" fill="{EYE}"/>')
    s.append(word("SOUP", cx, 292, 20, NAVY, weight=0.22, gap=0.34))
    s.append(f'<path d="M{cx - 50},336 C{cx - 20},344 {cx + 20},344 {cx + 50},336" fill="none" stroke="{TEAL}" stroke-width="4"/>')
    return "\n".join(s)


def logo():
    body = [defs(),
            '<ellipse cx="560" cy="486" rx="300" ry="14" fill="#d8cdb8" opacity=".6"/>',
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
