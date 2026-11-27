"""Generates lifepad's Montserrat fonts as LVGL 9 `lv_font_fmt_txt` C files in core/assets/.

Usage: python tools/gen_fonts.py <dir containing Montserrat-Medium.ttf, Montserrat-Bold.ttf and Montserrat-ExtraBold.ttf>

The TTFs come from Montserrat release v7.222 (github.com/JulietaUla/Montserrat, SIL OFL 1.1).
Glyphs are rendered with Pillow into plain (uncompressed) 4 bpp bitmaps, packed continuously
across rows as LVGL's lv_font_get_bitmap_fmt_txt expects. No kerning is generated.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "core" / "assets"

ASCII = "".join(chr(c) for c in range(0x20, 0x7F))
TEXT_EXTRA = "·−Ñ"  # middle dot, minus sign, N with tilde (player names)
# The screens are in English or Spanish: Spanish letters and marks for every text font.
SPANISH = "áéíóúüñÁÉÍÓÚÜ¿¡"
TEXT = ASCII + TEXT_EXTRA + SPANISH
DIGITS = "-0123456789"
# The boot screen's "Lifepad": only its letters.
WORDMARK = "Lifepad"

# name, ttf, pixel size, characters, tight (line box = glyph box), needs a built-in fallback for LV_SYMBOL_*
FONTS = [
    ("lp_font_life_84", "Montserrat-ExtraBold.ttf", 84, DIGITS, True, False),
    ("lp_font_life_104", "Montserrat-ExtraBold.ttf", 104, DIGITS, True, False),
    ("lp_font_life_120", "Montserrat-ExtraBold.ttf", 120, DIGITS, True, False),
    ("lp_font_title_34", "Montserrat-ExtraBold.ttf", 34, TEXT, False, False),
    ("lp_font_wordmark_46", "Montserrat-ExtraBold.ttf", 46, WORDMARK, False, False),
    ("lp_font_value_28", "Montserrat-ExtraBold.ttf", 28, TEXT, False, True),
    ("lp_font_bold_14", "Montserrat-Bold.ttf", 14, TEXT, False, True),
    ("lp_font_bold_16", "Montserrat-Bold.ttf", 16, TEXT, False, True),
    ("lp_font_bold_18", "Montserrat-Bold.ttf", 18, TEXT, False, True),
    # Captions, in the weight of LVGL's built-in Montserrat, which has no letters beyond ASCII.
    ("lp_font_caption_12", "Montserrat-Medium.ttf", 12, TEXT, False, True),
]


def render_glyph(font, ch):
    """Returns (adv_w in 1/16 px, box_w, box_h, ofs_x, ofs_y, 4-bit values row by row)."""
    adv = round(font.getlength(ch) * 16)
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    w, h = x1 - x0, y1 - y0
    if ch == " " or w <= 0 or h <= 0:
        return adv, 0, 0, 0, 0, []
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
    values = [(v * 15 + 127) // 255 for v in img.tobytes()]
    # LVGL measures ofs_y from the baseline up to the bottom of the box; Pillow's y grows downwards.
    return adv, w, h, x0, -y1, values


def pack_4bpp(values):
    out = bytearray()
    for i in range(0, len(values), 2):
        hi = values[i]
        lo = values[i + 1] if i + 1 < len(values) else 0
        out.append((hi << 4) | lo)
    return out


def ranges_of(codepoints):
    """Splits sorted code points into runs of consecutive values."""
    runs = []
    for cp in codepoints:
        if runs and cp == runs[-1][1] + 1:
            runs[-1][1] = cp
        else:
            runs.append([cp, cp])
    return runs


def c_bytes(data, indent="    ", per_line=16):
    lines = []
    for i in range(0, len(data), per_line):
        lines.append(indent + ", ".join(f"0x{b:02x}" for b in data[i:i + per_line]) + ",")
    return "\n".join(lines)


def generate(ttf_dir, name, ttf, size, chars, tight, needs_fallback):
    font = ImageFont.truetype(str(ttf_dir / ttf), size)
    codepoints = sorted({ord(c) for c in chars})

    bitmap = bytearray()
    dscs = ["    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id 0 reserved */,"]
    top = 0
    bottom = 0
    for cp in codepoints:
        adv, w, h, ox, oy, values = render_glyph(font, chr(cp))
        if w > 255 or h > 255 or not -128 <= ox <= 127 or not -128 <= oy <= 127:
            raise ValueError(f"{name}: glyph U+{cp:04X} does not fit LVGL's small glyph descriptor")
        dscs.append(f"    {{.bitmap_index = {len(bitmap)}, .adv_w = {adv}, .box_w = {w}, .box_h = {h}, "
                    f".ofs_x = {ox}, .ofs_y = {oy}}} /* U+{cp:04X} */,")
        bitmap += pack_4bpp(values)
        if h:
            top = max(top, oy + h)
            bottom = min(bottom, oy)

    if tight:
        # Digits-only fonts: the line box is exactly the glyphs, so labels center on the visible digits.
        line_height = top - bottom
        base_line = -bottom
    else:
        ascent, descent = font.getmetrics()
        line_height = ascent + descent
        base_line = descent

    cmaps = []
    glyph_id = 1
    for start, end in ranges_of(codepoints):
        length = end - start + 1
        cmaps.append(f"    {{.range_start = {start}, .range_length = {length}, .glyph_id_start = {glyph_id}, "
                     ".unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, "
                     ".type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},")
        glyph_id += length

    # LVGL is a DLL under MSVC, so its fonts' addresses are not constant initializers: fonts that need
    # a fallback stay writable and the UI sets `.fallback` at startup (see lpui_theme_init).
    qualifier = "" if needs_fallback else "const "
    return f"""/* Generated by tools/gen_fonts.py from {ttf} ({size} px, 4 bpp). Do not edit.
 * Montserrat: Copyright 2011 The Montserrat Project Authors, SIL Open Font License 1.1 (see OFL.txt). */
#include "lp_assets.h"

static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {{
{c_bytes(bitmap)}
}};

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {{
{chr(10).join(dscs)}
}};

static const lv_font_fmt_txt_cmap_t cmaps[] = {{
{chr(10).join(cmaps)}
}};

static const lv_font_fmt_txt_dsc_t font_dsc = {{
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = {len(cmaps)},
    .bpp = 4,
    .kern_classes = 0,
    .bitmap_format = LV_FONT_FMT_TXT_PLAIN,
}};

{qualifier}lv_font_t {name} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {line_height},
    .base_line = {base_line},
    .subpx = LV_FONT_SUBPX_NONE,
    .underline_position = -1,
    .underline_thickness = 1,
    .dsc = &font_dsc,
}};
"""


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    ttf_dir = Path(sys.argv[1])
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, ttf, size, chars, tight, needs_fallback in FONTS:
        (OUT_DIR / f"{name}.c").write_text(generate(ttf_dir, name, ttf, size, chars, tight, needs_fallback),
                                           encoding="utf-8", newline="\n")
        print(f"wrote {name}.c")


if __name__ == "__main__":
    main()
