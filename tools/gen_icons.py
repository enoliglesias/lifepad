"""Draws lifepad's icons, dice and coin parts as LVGL 9 images in core/assets/lp_icons.c.

Usage: python tools/gen_icons.py

Shapes are drawn here from polygons, circles and lines, supersampled 8x with Pillow. Icons are A8
alpha masks, which LVGL colors with the `image_recolor` style; the dice keep their own colors and
shading, so they are ARGB8888. The only third-party artwork is the two mana symbols on the coin,
kept below as the SVG path data of the Mana font (https://github.com/andrewgioia/mana, v1.18.0,
by Andrew Gioia, SIL Open Font License 1.1; the symbols are (c) Wizards of the Coast).
"""

import math
import re
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "core" / "assets" / "lp_icons.c"
SS = 8  # supersampling factor


def bezier(p0, p1, p2, p3, steps=16):
    pts = []
    for i in range(1, steps + 1):
        t = i / steps
        u = 1 - t
        pts.append((u ** 3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t ** 3 * p3[0],
                    u ** 3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t ** 3 * p3[1]))
    return pts


class Canvas:
    """Draws in a view box of `vw` x `vh` units starting at (`ox`, `oy`) onto a `w` x `h` pixel image:
    an alpha mask, or with `color` an RGBA image whose fills take (r, g, b, a) tuples."""

    def __init__(self, w, h, vw, vh, ox=0, oy=0, color=False):
        self.w, self.h = w, h
        self.ox, self.oy = ox, oy
        self.sx, self.sy = w * SS / vw, h * SS / vh
        self.img = Image.new("RGBA" if color else "L", (w * SS, h * SS), 0)
        self.draw = ImageDraw.Draw(self.img)

    def pt(self, p):
        return ((p[0] - self.ox) * self.sx, (p[1] - self.oy) * self.sy)

    def polygon(self, pts, alpha=255):
        self.draw.polygon([self.pt(p) for p in pts], fill=alpha)

    def outline(self, pts, width, alpha=255):
        """Closed outline with round joints."""
        self.line(list(pts) + [pts[0]], width, alpha)

    def ellipse(self, cx, cy, rx, ry, alpha=255):
        self.draw.ellipse([self.pt((cx - rx, cy - ry)), self.pt((cx + rx, cy + ry))], fill=alpha)

    def path_evenodd(self, subpaths):
        """Fills closed polygons with the even-odd rule: a polygon inside another cuts a hole. Alpha masks only."""
        acc = Image.new("L", self.img.size, 0)
        for poly in subpaths:
            layer = Image.new("L", self.img.size, 0)
            ImageDraw.Draw(layer).polygon([self.pt(q) for q in poly], fill=255)
            acc = ImageChops.difference(acc, layer)
        self.img.paste(255, mask=acc)

    def circle(self, cx, cy, r, alpha=255, width=None):
        box = [self.pt((cx - r, cy - r)), self.pt((cx + r, cy + r))]
        if width is None:
            self.draw.ellipse(box, fill=alpha)
        else:
            self.draw.ellipse(box, outline=alpha, width=round(width * self.sx))

    def rect(self, x, y, w, h, radius=0, alpha=255, width=None):
        box = [self.pt((x, y)), self.pt((x + w, y + h))]
        r = radius * self.sx
        if width is None:
            self.draw.rounded_rectangle(box, radius=r, fill=alpha)
        else:
            self.draw.rounded_rectangle(box, radius=r, outline=alpha, width=round(width * self.sx))

    def line(self, pts, width, alpha=255):
        self.draw.line([self.pt(p) for p in pts], fill=alpha, width=round(width * self.sx), joint="curve")
        for p in (pts[0], pts[-1]):
            self.circle(p[0], p[1], width / 2, alpha)

    def mask(self):
        return self.img.resize((self.w, self.h), Image.Resampling.BOX)

    def argb(self):
        # Premultiplied while resampling, so transparent pixels do not darken the edges.
        return self.img.convert("RGBa").resize((self.w, self.h), Image.Resampling.BOX).convert("RGBA")


def crown(c):
    c.polygon([(4, 9), (14, 18), (24, 4), (34, 18), (44, 9), (40, 24), (8, 24)])
    for x, y in ((4, 8), (24, 4), (44, 8)):
        c.circle(x, y, 3)
    c.rect(8, 26, 32, 4, radius=1.5)


def drop(c):
    c.polygon([(8, 1), (3.4, 9), (12.6, 9)])
    c.circle(8, 10.4, 4.7)


def dice_icon(c):
    c.rect(3, 3, 18, 18, radius=4, width=2)
    for x, y in ((8, 8), (12, 12), (16, 16)):
        c.circle(x, y, 1.7)


def coin_icon(c):
    c.circle(12, 12, 9, width=2)
    c.circle(12, 12, 4.5, width=2)


def flag_icon(c):
    c.line([(5, 21), (5, 4), (16, 4), (14, 8), (16, 12), (5, 12)], width=2)


def trophy(c):
    cup = [(7, 3), (17, 3), (17, 8)] + bezier((17, 8), (17, 12), (15, 14), (12, 14))         + bezier((12, 14), (9, 14), (7, 12), (7, 8))
    c.polygon(cup)
    c.line([(7, 5), (4, 5), (4, 8), (7, 11)], width=1.8)
    c.line([(17, 5), (20, 5), (20, 8), (17, 11)], width=1.8)
    c.rect(11, 13, 2, 5)
    c.rect(7.5, 18, 9, 3, radius=1)


def summary_icon(c):
    for x, top in ((5, 10), (12, 4), (19, 13)):
        c.line([(x, 20), (x, top)], width=2)


def drain_icon(c):
    # Two blood drops, so it never reads as the single poison drop.
    c.polygon([(9, 2), (4.6, 10), (13.4, 10)])
    c.circle(9, 11.9, 4.9)
    c.polygon([(17.5, 12), (15, 16.4), (20, 16.4)])
    c.circle(17.5, 17.6, 2.9)


def history_icon(c):
    arc = [(12 + 8 * math.cos(math.radians(a)), 12 + 8 * math.sin(math.radians(a))) for a in range(225, 541, 15)]
    c.line(arc, width=2)
    c.line([(4, 4), (4, 8), (8, 8)], width=2)
    c.line([(12, 8), (12, 12), (15, 14)], width=2)


def keypad_icon(c):
    for row in range(3):
        for col in range(3):
            c.circle(6 + 6 * col, 5 + 6 * row, 2)
    c.circle(12, 22, 1.8)


def swap_icon(c):
    c.line([(4, 8), (19, 8)], width=2.2)
    c.line([(15, 4), (19, 8), (15, 12)], width=2.2)
    c.line([(20, 16), (5, 16)], width=2.2)
    c.line([(9, 12), (5, 16), (9, 20)], width=2.2)


def extra_turn_icon(c):
    # A clockwise turn of the arrow, as on the extra-turn row and the active pill.
    arc = [(12 + 7 * math.cos(math.radians(a)), 12 + 7 * math.sin(math.radians(a))) for a in range(0, 316, 15)]
    c.line(arc, width=2.2)
    c.line([(19, 4), (19, 8), (15, 8)], width=2.2)


def take_back_icon(c):
    # A hook arrow pointing back, before the name of the player who can take their turn back.
    c.line([(9, 5), (4, 10), (9, 15)], width=2.4)
    hook = [(14 + 5 * math.cos(math.radians(a)), 15 + 5 * math.sin(math.radians(a))) for a in range(-90, 91, 15)]
    c.line([(4, 10)] + hook + [(10, 20)], width=2.4)


def bell_icon(c):
    body = [(6, 17)] + bezier((6, 17), (6, 13), (6, 11), (6, 11)) + bezier((6, 11), (6, 7.7), (8.7, 5), (12, 5))         + bezier((12, 5), (15.3, 5), (18, 7.7), (18, 11)) + [(18, 17), (20, 19), (4, 19)]
    c.polygon(body)
    c.circle(12, 3.6, 1.6)
    c.line([(10, 21.6), (14, 21.6)], width=2)


def play_icon(c):
    c.polygon([(7, 4.5), (20, 12), (7, 19.5)])


def layout_icon(c):
    # Four panels, as on a four-player table.
    for x, y in ((3, 3), (13, 3), (3, 13), (13, 13)):
        c.rect(x, y, 8, 8, radius=2)


def gear_icon(c):
    c.circle(12, 12, 7, width=2)
    c.circle(12, 12, 3.2, width=2)
    for a in range(0, 360, 45):
        dx, dy = math.cos(math.radians(a)), math.sin(math.radians(a))
        c.line([(12 + 7 * dx, 12 + 7 * dy), (12 + 10 * dx, 12 + 10 * dy)], width=2)


def pages_icon(c):
    # Six squares: the pages of the main menu, as the Go to sheet lays them out.
    for x in (3, 10, 17):
        for y in (6, 13):
            c.rect(x, y, 4.5, 4.5, radius=1)


def info_icon(c):
    # A ring with an i (dot and stem): About, beside the Settings title.
    c.circle(12, 12, 9, width=2)
    c.circle(12, 7.4, 1.6)
    c.rect(10.7, 10.2, 2.6, 7.6, radius=1.3)


# ---------- Logo ----------

# The four default seat colors in their seats of a four-player game, blue and green on top, red and violet below,
# listed top left, top right, bottom left, bottom right, with the quarter's corner and its sign, crossed: minus top
# left and bottom right, plus in the other two. Then the bg and accent tokens.
LOGO_SEATS = ((0x1a6dcc, 4, 4, False), (0x15803d, 52, 4, True), (0xc5483a, 4, 52, True), (0x7e22ce, 52, 52, False))
LOGO_DARK = 0x0c0d10
LOGO_HUB = 0xf0b94d


def logo(c):
    """The four-player table from above: the seat colors in their quarters of a rounded square like the screen,
    dark gaps, a gold hub ringed in the background color, and crossed signs: a minus top left and bottom right, a
    plus in the other two."""
    for color, x, y, plus in LOGO_SEATS:
        fill = _mix(color, 0, 0)
        # Only the quarter's outer corner is rounded: two square-cornered bands cover the other three.
        c.rect(x, y, 44, 44, radius=22, alpha=fill)
        c.rect(x + (0 if x > 50 else 22), y, 22, 44, alpha=fill)
        c.rect(x, y + (0 if y > 50 else 22), 44, 22, alpha=fill)
        # White at 92 % over the quarter, as an opaque color: the canvas does not blend.
        glyph = _mix(color, 0xffffff, .92)
        cx, cy = x + 22, y + 22
        c.rect(cx - 9, cy - 3, 18, 6, radius=3, alpha=glyph)
        if plus:
            c.rect(cx - 3, cy - 9, 6, 18, radius=3, alpha=glyph)
    c.circle(50, 50, 13, alpha=_mix(LOGO_DARK, 0, 0))
    c.circle(50, 50, 9, alpha=_mix(LOGO_HUB, 0, 0))


def logo_small(c):
    """The logo for 16 px, on whole pixels: 7 px quarters with 1 px gaps (15 px, one row and column left empty) and
    the gold hub, without the signs, which would only be smudges at this size."""
    for color, x, y, _ in LOGO_SEATS:
        fill = _mix(color, 0, 0)
        qx, qy = (0 if x < 50 else 8), (0 if y < 50 else 8)
        c.rect(qx, qy, 7, 7, radius=3, alpha=fill)
        c.rect(qx + (0 if qx else 3), qy, 4, 7, alpha=fill)
        c.rect(qx, qy + (0 if qy else 3), 7, 4, alpha=fill)
    c.circle(7.5, 7.5, 3.3, alpha=_mix(LOGO_DARK, 0, 0))
    c.circle(7.5, 7.5, 2.3, alpha=_mix(LOGO_HUB, 0, 0))


def battery_icon(c):
    # Outline and nub only: the UI draws the fill as a box as wide as the level.
    c.rect(1, 1, 21, 12, radius=3, width=2)
    c.rect(23, 4.5, 2.5, 5, radius=1)


def battery_empty_icon(c):
    # The battery empty card's: the outline with the sliver of fill the indicators show at 0 %.
    battery_icon(c)
    c.rect(4, 4, 2, 6, radius=1)


def power_icon(c):
    # The usual power symbol: a ring open at the top and a bar through the gap.
    arc = [(12 + 8 * math.cos(math.radians(a)), 13 + 8 * math.sin(math.radians(a))) for a in range(-55, 236, 5)]
    c.line(arc, width=2.6)
    c.line([(12, 3), (12, 12)], width=2.6)


def bolt_icon(c):
    c.polygon([(6.5, 0), (0.5, 8), (4.5, 8), (3.5, 14), (9.5, 5.5), (5.5, 5.5)])


# ---------- Dice ----------
# Facets per die in a 100x100 box; the first is the front face, which carries the number (its
# position is mirrored in ui_tools.c). The d4 and d6 are seen from above a corner, the others face-on.

def _ring(n, r, k0=0):
    return [(50 + r * math.cos(-math.pi / 2 + (i + k0) * 2 * math.pi / n),
             50 + r * math.sin(-math.pi / 2 + (i + k0) * 2 * math.pi / n)) for i in range(n)]


def _facets():
    o12, i12 = _ring(10, 48), _ring(5, 27)
    H = [(50, 2), (94, 26), (94, 74), (50, 98), (6, 74), (6, 26)]
    T = [(50, 17), (85, 77), (15, 77)]
    E = {"t": (50, 2), "l": (5, 50), "bl": (13, 84), "b": (50, 98), "br": (87, 84), "r": (95, 50)}
    K = {"t": (50, 2), "l": (4, 40), "ll": (8, 66), "b": (50, 98), "lr": (92, 66), "r": (96, 40),
         "fl": (27, 67), "fb": (50, 79), "fr": (73, 67)}
    return {
        4: [[(50, 34), (80, 86), (20, 86)], [(50, 5), (50, 34), (20, 86), (4, 90)],
            [(50, 5), (96, 90), (80, 86), (50, 34)], [(4, 90), (20, 86), (80, 86), (96, 90)]],
        6: [[(10, 32), (70, 32), (70, 92), (10, 92)], [(10, 32), (30, 12), (90, 12), (70, 32)],
            [(70, 32), (90, 12), (90, 72), (70, 92)]],
        8: [[E["t"], E["br"], E["bl"]], [E["t"], E["bl"], E["l"]], [E["t"], E["r"], E["br"]],
            [E["bl"], E["br"], E["b"]]],
        10: [[K["t"], K["fr"], K["fb"], K["fl"]], [K["t"], K["fl"], K["ll"], K["l"]],
             [K["t"], K["r"], K["lr"], K["fr"]], [K["ll"], K["fl"], K["fb"], K["b"]],
             [K["fr"], K["lr"], K["b"], K["fb"]]],
        12: [i12] + [[i12[i], o12[2 * i], o12[2 * i + 1], o12[(2 * i + 2) % 10], i12[(i + 1) % 5]]
                     for i in range(5)],
        20: [T, [H[5], H[0], T[0]], [H[0], H[1], T[0]], [H[1], T[1], T[0]], [H[1], H[2], T[1]],
             [H[2], H[3], T[1]], [H[3], T[2], T[1]], [H[3], H[4], T[2]], [H[4], H[5], T[2]],
             [H[5], T[0], T[2]]],
    }


FACETS = _facets()
# One color per type, from the seat palette.
DIE_COLOR = {4: 0xb23a48, 6: 0x0f6e8c, 8: 0x1d7a5f, 10: 0x7b45a6, 12: 0xa4531f, 20: 0x3d4fb0}
# The die's view box leaves room for the gold outline and the shadow below.
DIE_VIEW = (-6, -6, 112, 118)


def _mix(color, other, k):
    a = [(color >> s) & 0xff for s in (16, 8, 0)]
    b = [(other >> s) & 0xff for s in (16, 8, 0)]
    return tuple(round(x + (y - x) * k) for x, y in zip(a, b)) + (255,)


def _tone(color, poly, front):
    """Three tones lit from the top left: a facet facing the light is lighter, one facing away darker."""
    if front:
        return _mix(color, 0xffffff, .12)
    cx = sum(q[0] for q in poly) / len(poly) - 50
    cy = sum(q[1] for q in poly) / len(poly) - 50
    k = (-.6 * cx - .8 * cy) / max(1, math.hypot(cx, cy))
    if k > .35:
        return _mix(color, 0xffffff, .3)
    return _mix(color, 0x000000, .38 if k < -.35 else .14)


def die(sides, shadow=True):
    def draw(c):
        if shadow:
            c.ellipse(50, 104, 38, 6, (0, 0, 0, 89))
        color = DIE_COLOR[sides]
        for i, f in enumerate(FACETS[sides]):
            c.polygon(f, _tone(color, f, i == 0))
        for f in FACETS[sides]:
            c.outline(f, 1.6, _mix(color, 0x000000, .45))
    return draw


def die_outline(sides):
    """The silhouette grown by 3.5 units: drawn behind the die, it shows as a ring."""
    def draw(c):
        for f in FACETS[sides]:
            c.polygon(f)
            c.outline(f, 7)
    return draw


# ---------- Coin ----------

def coin_beads(c):
    for i in range(32):
        a = i * math.pi / 16
        c.circle(90 + 86 * math.cos(a), 90 + 86 * math.sin(a), 2.6)


# The Mana font's black ("b", a skull) and white ("w", a sun) symbols, as its 32x32 SVGs give them.
MANA_B = (
    "M31.406 15.477c0 2.089-0.76 3.513-2.279 4.273-0.444 0.222-1.836 0.522-4.178 0.902-1.519 0.254-2.278 0.839-2.278 1.756v3.845c0 0.16 0.047 0.649 0.142 1.472l0.143 1.52c0 0.475-0.111 1.251-0.333 2.327-0.601 0.126-1.298 0.268-2.089 0.428-0.254-0.951-0.38-1.599-0.38-1.948 0-0.157 0.040-0.396 0.119-0.712 0.078-0.316 0.12-0.553 0.12-0.713 0-0.22-0.197-0.838-0.59-1.85h-0.736c-0.098 0.158-0.13 0.364-0.098 0.617 0.126 0.538 0.174 0.997 0.143 1.377-0.538 0.38-1.282 0.886-2.232 1.519-0.222-0.063-0.3-0.095-0.238-0.095v-3.371c-0.062-0.157-0.221-0.22-0.475-0.19h-0.569l-0.569 4.462c-0.444 0.032-0.981 0.032-1.614 0-0.223-1.044-0.617-2.594-1.187-4.652h-0.38c-0.349 1.109-0.538 1.711-0.57 1.805 0 0.126 0.039 0.371 0.119 0.735 0.078 0.364 0.118 0.609 0.118 0.736 0 0.095-0.032 0.332-0.095 0.712l-0.143 1.139c-0.064 0.063-0.143 0.095-0.237 0.095-0.949 0-1.583-0.237-1.899-0.711-0.316-0.475-0.444-1.14-0.38-1.995l0.38-5.696c0-0.095 0.031-0.222 0.095-0.38 0.062-0.158 0.095-0.269 0.095-0.332 0-0.254-0.269-0.76-0.807-1.52-0.094-0.031-0.586-0.143-1.471-0.333-0.539-0.126-1.599-0.348-3.181-0.665-2.185-0.41-3.276-2.167-3.276-5.269 0-4.621 1.9-8.466 5.698-11.536 0.157 0.855 0.427 1.993 0.806 3.418 0.285 0.064 0.903 0.206 1.852 0.427 0.191 0.064 1.156 0.412 2.897 1.045-0.887-0.538-2.042-1.408-3.466-2.611-0.538-0.633-0.807-1.692-0.807-3.18 0-0.348 0.602-0.76 1.805-1.236 1.075-0.443 1.883-0.695 2.421-0.759 1.709-0.22 3.022-0.333 3.941-0.333 3.955 0 7.151 1.014 9.588 3.039-0.79 0.918-2.152 1.898-4.082 2.942 0.76 0.032 1.868-0.268 3.323-0.902 1.455-0.632 2.073-0.949 1.852-0.949 0.253 0 0.76 0.507 1.52 1.519 0.569 0.759 1.028 1.441 1.377 2.041 1.012 1.805 1.692 3.751 2.042 5.839 0 0.729 0.015 1.251 0.047 1.567v0.38h0.001z"
    "M13.224 16.332c0-1.361-0.594-2.651-1.78-3.87s-2.461-1.827-3.822-1.827c-1.203 0-2.263 0.51-3.181 1.529s-1.377 2.151-1.377 3.393c0 1.082 0.522 1.784 1.567 2.102 0.665 0.192 1.597 0.303 2.801 0.334h2.611c2.119 0.032 3.181-0.522 3.181-1.661z"
    "M18.398 22.219v-1.472c-0.221-0.411-0.443-0.838-0.664-1.282-0.19-0.634-0.538-1.52-1.045-2.659l-0.523 5.555c0 0.444-0.095 0.665-0.285 0.665-0.126 0-0.221-0.031-0.285-0.094-0.222-3.355-0.333-4.811-0.333-4.369v-1.661c-0.064-0.096-0.142-0.143-0.237-0.143-1.077 1.109-1.614 2.897-1.614 5.365 0 1.361 0.125 2.2 0.379 2.517 0.254-0.063 0.538-0.174 0.855-0.332 0.126-0.064 0.49-0.095 1.093-0.095 0.6 0 1.329 0.19 2.183 0.569 0.316 0 0.475-0.854 0.475-2.562z"
    "M29.127 15.604c0-1.275-0.475-2.413-1.424-3.416s-2.042-1.505-3.275-1.505c-1.329 0-2.572 0.608-3.727 1.827s-1.733 2.492-1.733 3.822c0 1.108 0.538 1.661 1.614 1.661h5.459c2.057-0.031 3.086-0.828 3.086-2.389z"
)
MANA_W = (
    "M31.915 18.358c-2.189-1.234-3.593-1.852-4.21-1.852-0.448 0-0.799 0.344-1.052 1.032s-0.758 1.031-1.515 1.031c-0.309 0-0.94-0.112-1.895-0.336-0.533 0.814-0.8 1.334-0.8 1.558 0 0.309 0.23 0.673 0.689 1.095s0.846 0.631 1.162 0.631c0.201 0 0.473-0.042 0.817-0.127 0.344-0.083 0.574-0.126 0.689-0.126 0.345 0 0.516 0.632 0.516 1.895 0 1.207-0.28 3.059-0.842 5.558-0.73-2.863-1.502-4.295-2.315-4.295-0.113 0-0.344 0.084-0.695 0.254-0.351 0.168-0.611 0.252-0.779 0.252-0.814 0-1.543-0.743-2.189-2.232-1.291 0.197-1.937 0.857-1.937 1.98 0 0.562 0.259 1.010 0.779 1.347 0.518 0.336 0.779 0.576 0.779 0.716 0 0.759-1.109 1.924-3.327 3.495-1.178 0.842-1.993 1.431-2.441 1.768 0.392-0.505 0.785-1.164 1.179-1.978 0.448-0.926 0.673-1.642 0.673-2.148 0-0.28-0.323-0.674-0.968-1.179s-0.968-1.038-0.968-1.599c0-0.477 0.168-1.066 0.505-1.768-0.365-0.421-0.799-0.632-1.305-0.632-1.123 0-1.684 0.366-1.684 1.095 0-0.505 0-0.127 0 1.137 0.027 0.926-0.674 1.39-2.106 1.39-1.094 0-2.934-0.253-5.515-0.758 2.919-0.73 4.379-1.572 4.379-2.526 0 0.112-0.056-0.224-0.168-1.011-0.113-0.869 0.505-1.656 1.852-2.357-0.253-1.291-0.925-1.938-2.021-1.938-0.168 0-0.478 0.295-0.926 0.883-0.449 0.591-0.87 0.885-1.262 0.885-0.674 0-1.545-0.73-2.61-2.19-0.506-0.729-1.278-1.81-2.316-3.242 0.645 0.338 1.291 0.674 1.937 1.011 0.842 0.392 1.515 0.589 2.021 0.589 0.393 0 0.779-0.344 1.158-1.032s0.877-1.032 1.495-1.032c0.085 0 0.646 0.168 1.684 0.506 0.533-0.814 0.8-1.418 0.8-1.811 0-0.337-0.204-0.723-0.611-1.158s-0.779-0.652-1.116-0.652c-0.141 0-0.358 0.042-0.653 0.126-0.294 0.084-0.512 0.127-0.652 0.127-0.506 0-0.758-0.632-0.758-1.895 0-0.337 0.323-2.259 0.969-5.768-0.029 0.42 0.154 1.207 0.547 2.357 0.477 1.404 1.038 2.105 1.685 2.105 0.111 0 0.336-0.084 0.673-0.253s0.603-0.252 0.8-0.252c0.645 0 1.178 0.365 1.6 1.094l0.632 1.137c0.589 0 1.081-0.21 1.473-0.631s0.59-0.927 0.59-1.516c0-0.617-0.259-1.088-0.779-1.411s-0.78-0.568-0.78-0.737c0-0.59 0.927-1.586 2.779-2.989 1.487-1.122 2.456-1.782 2.906-1.979-1.207 1.628-1.811 2.82-1.811 3.579 0 0.393 0.238 0.815 0.716 1.263 0.589 0.533 0.926 0.912 1.010 1.137 0.28 0.647 0.252 1.53-0.084 2.653 0.758 0.534 1.333 0.8 1.727 0.8 0.813 0 1.221-0.422 1.221-1.263 0-0.084-0.035-0.351-0.105-0.8-0.071-0.449-0.091-0.702-0.064-0.758 0.112-0.393 0.884-0.59 2.316-0.59 0.898 0 2.764 0.253 5.6 0.758-0.618 0.168-1.544 0.42-2.779 0.758-1.123 0.337-1.685 0.716-1.685 1.137 0 0.197 0.070 0.533 0.211 1.010s0.211 0.828 0.211 1.053c0 0.392-0.253 0.758-0.758 1.094l-1.432 1.011c0.337 0.618 0.561 0.983 0.674 1.094 0.28 0.336 0.659 0.505 1.137 0.505 0.337 0 0.645-0.295 0.926-0.884s0.73-0.884 1.347-0.884c0.758 0 1.614 0.702 2.569 2.106 0.532 0.788 1.36 1.98 2.483 3.58z"
    "M22.569 15.917c0-1.796-0.66-3.354-1.98-4.674s-2.877-1.979-4.673-1.979c-1.825 0-3.397 0.653-4.716 1.959s-1.993 2.87-2.021 4.694c-0.029 1.796 0.638 3.347 2 4.651 1.362 1.305 2.94 1.959 4.736 1.959 1.909 0 3.501-0.625 4.778-1.874 1.278-1.248 1.902-2.827 1.875-4.736z"
    "M21.937 15.917c0 1.712-0.576 3.131-1.727 4.252-1.152 1.124-2.583 1.685-4.295 1.685-1.656 0-3.074-0.575-4.252-1.727-1.178-1.15-1.768-2.554-1.768-4.21 0-1.627 0.596-3.025 1.788-4.189 1.194-1.165 2.604-1.748 4.232-1.748s3.038 0.589 4.232 1.769c1.193 1.179 1.79 2.568 1.79 4.168z"
)


def svg_subpaths(d):
    """Flattens SVG path data (M, L, H, V, C, S, Z, absolute or relative) into closed polygons."""
    tokens = re.findall(r"[MmLlHhVvCcSsZz]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?", d)
    polys, poly = [], []
    cur, start, ctrl = (0.0, 0.0), (0.0, 0.0), None
    i, cmd = 0, None
    while i < len(tokens):
        if tokens[i].isalpha():
            cmd = tokens[i]
            i += 1
            if cmd in "Zz":
                if poly:
                    polys.append(poly)
                poly, cur, ctrl = [], start, None
                continue
        rel = cmd.islower()
        c = cmd.upper()
        n = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4}[c]
        v = [float(x) for x in tokens[i:i + n]]
        i += n
        ox, oy = cur if rel else (0.0, 0.0)
        if c == "M":
            if poly:
                polys.append(poly)
            cur = start = (ox + v[0], oy + v[1])
            poly, ctrl = [cur], None
            cmd = "l" if rel else "L"  # extra pairs after a move are lines
        elif c in "LHV":
            if c == "L":
                cur = (ox + v[0], oy + v[1])
            elif c == "H":
                cur = ((cur[0] if rel else 0.0) + v[0], cur[1])
            else:
                cur = (cur[0], (cur[1] if rel else 0.0) + v[0])
            poly.append(cur)
            ctrl = None
        else:
            if c == "C":
                p1 = (ox + v[0], oy + v[1])
                p2, end = (ox + v[2], oy + v[3]), (ox + v[4], oy + v[5])
            else:
                p1 = (2 * cur[0] - ctrl[0], 2 * cur[1] - ctrl[1]) if ctrl else cur
                p2, end = (ox + v[0], oy + v[1]), (ox + v[2], oy + v[3])
            poly += bezier(cur, p1, p2, end, 12)
            cur, ctrl = end, p2
    if poly:
        polys.append(poly)
    return polys


def mana(d):
    def draw(c):
        c.path_evenodd(svg_subpaths(d))
    return draw


# A8 masks: C name, drawing function, pixel width, pixel height, view box width, view box height and,
# optionally, the view box origin x, y (0, 0 when left out)
ICONS = [
    ("lp_icon_crown_14", crown, 21, 14, 48, 32),
    ("lp_icon_crown_16", crown, 24, 16, 48, 32),
    ("lp_icon_crown_24", crown, 36, 24, 48, 32),
    ("lp_icon_crown_48", crown, 72, 48, 48, 32),
    ("lp_icon_drop_14", drop, 14, 14, 16, 16),
    ("lp_icon_drop_18", drop, 18, 18, 16, 16),
    ("lp_icon_dice_24", dice_icon, 24, 24, 24, 24),
    ("lp_icon_coin_24", coin_icon, 24, 24, 24, 24),
    ("lp_icon_flag_24", flag_icon, 24, 24, 24, 24),
    ("lp_icon_trophy_24", trophy, 24, 24, 24, 24),
    ("lp_icon_trophy_56", trophy, 56, 56, 24, 24),
    ("lp_icon_trophy_64", trophy, 64, 64, 24, 24),
    ("lp_icon_summary_24", summary_icon, 24, 24, 24, 24),
    ("lp_icon_drain_24", drain_icon, 24, 24, 24, 24),
    ("lp_icon_history_24", history_icon, 24, 24, 24, 24),
    ("lp_icon_keypad_24", keypad_icon, 24, 24, 24, 24),
    ("lp_icon_swap_24", swap_icon, 24, 24, 24, 24),
    ("lp_icon_swap_14", swap_icon, 14, 14, 24, 24),
    ("lp_icon_bell_24", bell_icon, 24, 24, 24, 24),
    ("lp_icon_bell_14", bell_icon, 14, 14, 24, 24),
    ("lp_icon_extra_turn_24", extra_turn_icon, 24, 24, 24, 24),
    ("lp_icon_extra_turn_14", extra_turn_icon, 14, 14, 24, 24),
    ("lp_icon_take_back_14", take_back_icon, 14, 14, 24, 24),
    ("lp_icon_play_24", play_icon, 24, 24, 24, 24),
    ("lp_icon_layout_24", layout_icon, 24, 24, 24, 24),
    ("lp_icon_gear_24", gear_icon, 24, 24, 24, 24),
    ("lp_icon_pages_22", pages_icon, 22, 22, 24, 24),
    ("lp_icon_info_22", info_icon, 22, 22, 24, 24),
    ("lp_icon_battery_26", battery_icon, 26, 14, 26, 14),
    ("lp_icon_bolt_14", bolt_icon, 10, 14, 10, 14),
    ("lp_icon_battery_empty_78", battery_empty_icon, 78, 42, 26, 14),
    ("lp_icon_power_40", power_icon, 40, 40, 24, 24),
    ("lp_coin_beads", coin_beads, 180, 180, 180, 180),
    ("lp_mana_b_88", mana(MANA_B), 88, 88, 32, 32),
    ("lp_mana_w_88", mana(MANA_W), 88, 88, 32, 32),
    ("lp_mana_b_16", mana(MANA_B), 16, 16, 32, 32),
    ("lp_mana_w_16", mana(MANA_W), 16, 16, 32, 32),
] + [(f"lp_die_d{s}_outline", die_outline(s), 110, 116) + DIE_VIEW[2:] + DIE_VIEW[:2] for s in DIE_COLOR]

# ARGB8888 images: C name, drawing function, pixel width, pixel height, view box width, height, origin x, y
COLOR_IMAGES = [(f"lp_die_d{s}", die(s), 110, 116) + DIE_VIEW[2:] + DIE_VIEW[:2] for s in DIE_COLOR] + [
    # Tighter than DIE_VIEW (no shadow or outline) and 4 units per pixel both ways.
    (f"lp_die_mini_d{s}", die(s, shadow=False), 26, 27, 104, 108, -2, -4) for s in DIE_COLOR
] + [("lp_logo_16", logo_small, 16, 16, 16, 16)] + [(f"lp_logo_{s}", logo, s, s, 100, 100) for s in (64, 150)]


def main():
    parts = ['/* Generated by tools/gen_icons.py. Do not edit. */',
             '#include "lp_assets.h"', '']
    images = [(name, fn, w, h, (vw, vh) + tuple(rest), False) for name, fn, w, h, vw, vh, *rest in ICONS]
    images += [(name, fn, w, h, view, True) for name, fn, w, h, *view in COLOR_IMAGES]
    for name, fn, w, h, view, color in images:
        canvas = Canvas(w, h, *view, color=color)
        fn(canvas)
        if color:
            # LVGL's ARGB8888 is little endian: blue, green, red, alpha.
            r, g, b, a = canvas.argb().split()
            data = Image.merge("RGBA", (b, g, r, a)).tobytes()
        else:
            data = canvas.mask().tobytes()
        rows = []
        for i in range(0, len(data), 24):
            rows.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
        # Aligned like LVGL's own image converter does, which 32-bit pixels need on the device.
        parts.append(f"static LV_ATTRIBUTE_LARGE_CONST LV_ATTRIBUTE_MEM_ALIGN const uint8_t {name}_data[] = {{")
        parts += rows
        parts.append("};")
        parts.append("")
        parts.append(f"const lv_image_dsc_t {name} = {{")
        cf, stride = ("LV_COLOR_FORMAT_ARGB8888", w * 4) if color else ("LV_COLOR_FORMAT_A8", w)
        parts.append(f"    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = {cf}, "
                     f".w = {w}, .h = {h}, .stride = {stride}}},")
        parts.append(f"    .data_size = sizeof({name}_data),")
        parts.append(f"    .data = {name}_data,")
        parts.append("};")
        parts.append("")
    OUT.write_text("\n".join(parts), encoding="utf-8", newline="\n")
    print(f"wrote {OUT.name} ({len(images)} images)")


if __name__ == "__main__":
    main()
