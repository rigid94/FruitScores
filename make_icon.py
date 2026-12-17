#!/usr/bin/env python3
"""make_icon.py icon.png [FONT] - draws FruitScores' home icon: a red apple leaning forward with a slice cut through it and
"FSPN" on its side, a parody of a sports channel's look. Our own drawing; the letters are FONT's (a heavy one, here Windows'
Segoe UI Black), not the channel's."""
import sys
from PIL import Image, ImageChops, ImageDraw, ImageFont

def main(out, font='C:/Windows/Fonts/seguibl.ttf'):
    S = 1024; red, leaf, white = (214, 16, 24, 255), (46, 160, 67, 255), (255, 255, 255, 255)
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.line([(512, 300), (520, 200), (566, 112)], fill=(92, 52, 30, 255), width=40, joint='curve')          # stem
    a = Image.new('L', (S, S), 0); b = Image.new('L', (S, S), 0)                                           # leaf: where two circles meet
    ImageDraw.Draw(a).ellipse((560, 60, 860, 360), fill=255); ImageDraw.Draw(b).ellipse((500, -70, 800, 230), fill=255)
    im.paste(leaf, (0, 0), ImageChops.multiply(a, b))
    half = [(512, 306), (590, 246), (710, 222), (836, 262), (916, 372), (928, 520), (884, 692), (796, 844), (690, 928), (596, 932), (512, 904)]
    pts = half + [(1024 - x, y) for x, y in half[-2:0:-1]]; n = len(pts); line = []                        # apple: a smooth line through these
    for i in range(n):
        p = [pts[(i + k) % n] for k in (-1, 0, 1, 2)]
        for j in range(24):
            t = j / 24; line.append(tuple(.5 * (2 * p[1][c] + (p[2][c] - p[0][c]) * t + (2 * p[0][c] - 5 * p[1][c] + 4 * p[2][c] - p[3][c]) * t * t + (3 * p[1][c] - p[0][c] - 3 * p[2][c] + p[3][c]) * t ** 3) for c in (0, 1)))
    d.polygon(line, fill=red)
    f = ImageFont.truetype(font, 256); w = d.textlength('FSPN', font=f)
    d.text((512 - w / 2, 604), 'FSPN', font=f, fill=white, anchor='lm')
    d.rectangle((0, 408, S, 446), fill=(0, 0, 0, 0))                                                       # the slice
    k = .16; im = im.transform((S, S), Image.AFFINE, (1, k, -k * 560, 0, 1, 0), Image.BICUBIC)            # leaning forward
    bg = Image.new('RGBA', (S, S), white); bg.alpha_composite(im); bg.resize((512, 512), Image.LANCZOS).save(out)
if __name__ == '__main__': main(*(sys.argv[1:] or ['icon.png']))
