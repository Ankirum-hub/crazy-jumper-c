#!/usr/bin/env python3
"""Bake the web game's fonts into bitmap atlases (PNG + .fnt text).

Usage: python3 tools/gen_font.py <path to web src/fonts.css> <out dir>

The web game embeds two font subsets in fonts.css as base64 WOFF:
  'CJ Display' (Montserrat Black) and 'CJ Text' (Poppins Bold), both SIL OFL.
Each is rendered at 2x the most common in-game size so text stays sharp up to 1080p.

.fnt format (one record per line, all numbers in atlas pixels):
  font <px size> <line height> <ascent>
  g <codepoint> <x> <y> <w> <h> <xoff> <yoff> <advance>
"""
import base64, io, re, sys
from PIL import Image, ImageDraw, ImageFont

FONTS = [("CJ Display", "display", 48), ("CJ Text", "text", 32)]
CHARS = [chr(c) for c in range(32, 127)] + list("éèàçù×←→↑↓…·")


def bake(data, size, out_png, out_fnt):
    font = ImageFont.truetype(io.BytesIO(data), size)
    ascent, descent = font.getmetrics()
    pad, x, y, row_h, width = 2, 2, 2, 0, 512
    glyphs = []
    tofu = bytes(font.getmask("\ue000"))  # what the font draws for a character it lacks
    for ch in CHARS:
        if font.getmask(ch).size == (0, 0) and ch != " ":
            continue
        if ord(ch) > 127 and bytes(font.getmask(ch)) == tofu:
            continue
        l, t, r, b = font.getbbox(ch, anchor="ls")
        w, h = max(r - l, 0), max(b - t, 0)
        if x + w + pad > width:
            x, y, row_h = 2, y + row_h + pad, 0
        glyphs.append((ch, x, y, w, h, l, t, font.getlength(ch)))
        x += w + pad
        row_h = max(row_h, h)
    height = 1 << (y + row_h + pad - 1).bit_length()
    img = Image.new("RGBA", (width, height), (255, 255, 255, 0))
    mask = Image.new("L", (width, height), 0)
    draw = ImageDraw.Draw(mask)
    for ch, gx, gy, w, h, l, t, adv in glyphs:
        if w and h:
            draw.text((gx - l, gy - t), ch, font=font, fill=255, anchor="ls")
    img.putalpha(mask)
    img.save(out_png)
    with open(out_fnt, "w", encoding="utf-8") as f:
        f.write(f"font {size} {ascent + descent} {ascent}\n")
        for ch, gx, gy, w, h, l, t, adv in glyphs:
            f.write(f"g {ord(ch)} {gx} {gy} {w} {h} {l} {t} {adv:.2f}\n")


def main():
    css = open(sys.argv[1], encoding="utf-8").read()
    out = sys.argv[2]
    for family, name, size in FONTS:
        m = re.search(r"font-family:'%s';src:url\(data:font/woff;base64,([^)]+)\)" % re.escape(family), css)
        if not m:
            sys.exit(f"font {family} not found")
        bake(base64.b64decode(m.group(1)), size, f"{out}/{name}.png", f"{out}/{name}.fnt")
        print("baked", name)


if __name__ == "__main__":
    main()
