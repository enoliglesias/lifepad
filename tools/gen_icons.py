"""Draws lifepad's own icons and dice shapes as LVGL 9 A8 images in core/assets/lp_icons.c.

Usage: python tools/gen_icons.py

Every shape is drawn here from polygons, circles and lines (no third-party artwork), supersampled
8x with Pillow and reduced to an alpha mask. LVGL colors A8 images with the `image_recolor` style.
"""

import math
from pathlib import Path

from PIL import Image, ImageDraw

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
    """Draws in a view box of `vw` x `vh` units onto a `w` x `h` pixel alpha mask."""

    def __init__(self, w, h, vw, vh):
        self.w, self.h = w, h
        self.sx, self.sy = w * SS / vw, h * SS / vh
        self.img = Image.new("L", (w * SS, h * SS), 0)
        self.draw = ImageDraw.Draw(self.img)

    def pt(self, p):
        return (p[0] * self.sx, p[1] * self.sy)

    def polygon(self, pts, alpha=255):
        self.draw.polygon([self.pt(p) for p in pts], fill=alpha)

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


def die_d4(c):
    c.polygon([(50, 6), (95, 90), (5, 90)])


def die_d6(c):
    c.rect(8, 8, 84, 84, radius=16)


def die_d8(c):
    c.polygon([(50, 3), (96, 50), (50, 97), (4, 50)])


def die_d10(c):
    c.polygon([(50, 3), (96, 40), (50, 97), (4, 40)])


def die_d12(c):
    c.polygon([(50, 3), (97, 37), (79, 94), (21, 94), (3, 37)])


def die_d20(c):
    c.polygon([(50, 2), (93, 26), (93, 74), (50, 98), (7, 74), (7, 26)])
    # Facet lines are drawn as partial transparency so they read as shading on any recolor.
    c.line([(50, 20), (80, 70), (20, 70), (50, 20)], width=3, alpha=150)


# C name, drawing function, pixel width, pixel height, view box width, view box height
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
    ("lp_die_d4", die_d4, 110, 110, 100, 100),
    ("lp_die_d6", die_d6, 110, 110, 100, 100),
    ("lp_die_d8", die_d8, 110, 110, 100, 100),
    ("lp_die_d10", die_d10, 110, 110, 100, 100),
    ("lp_die_d12", die_d12, 110, 110, 100, 100),
    ("lp_die_d20", die_d20, 110, 110, 100, 100),
]


def main():
    parts = ['/* Generated by tools/gen_icons.py. Do not edit. */',
             '#include "lp_assets.h"', '']
    for name, fn, w, h, vw, vh in ICONS:
        canvas = Canvas(w, h, vw, vh)
        fn(canvas)
        data = canvas.mask().tobytes()
        rows = []
        for i in range(0, len(data), 24):
            rows.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
        parts.append(f"static LV_ATTRIBUTE_LARGE_CONST const uint8_t {name}_data[] = {{")
        parts += rows
        parts.append("};")
        parts.append("")
        parts.append(f"const lv_image_dsc_t {name} = {{")
        parts.append(f"    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, "
                     f".w = {w}, .h = {h}, .stride = {w}}},")
        parts.append(f"    .data_size = sizeof({name}_data),")
        parts.append(f"    .data = {name}_data,")
        parts.append("};")
        parts.append("")
    OUT.write_text("\n".join(parts), encoding="utf-8", newline="\n")
    print(f"wrote {OUT.name} ({len(ICONS)} images)")


if __name__ == "__main__":
    main()
