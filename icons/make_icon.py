#!/usr/bin/env python3
# Maakt het RetroTunes-icoon in de stijl van de Sailfish-iconenset:
# de "blad"-vorm uit icon-launcher-template (86 x 86, rechtsboven een
# scherpe hoek, de rest rond), met een cassette in Commodore-64-kleuren.
# Schrijft harbour-retrotunes.svg plus de PNG's in 86/108/128/172.
#
# Gebruik: python3 icons/make_icon.py   (vereist Pillow)
import math
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = [86, 108, 128, 172]

# Kleuren
BG_A = "#2b1f6e"      # linksonder
BG_B = "#7b6cf2"      # rechtsboven
BODY = "#d6d2ff"
BODY_DARK = "#aaa3f2"
SHADOW = "#1b1450"
LABEL = "#fff7e4"
WINDOW = "#352879"
REEL = "#fff7e4"
TAPE = "#8a5f3a"
SCREW = "#9d96e6"
RAINBOW = ["#e8483f", "#f39a2b", "#f5d334", "#53b848", "#3f7fe0"]

# Vormen in 86 x 86-coördinaten: (soort, parameters..., kleur, dekking)
def shapes():
    s = []
    # schaduw van de cassette
    s.append(("rrect", 13, 27, 60, 40, 4.5, SHADOW, 0.35))
    # behuizing
    s.append(("rrect", 13, 24, 60, 40, 4.5, BODY, 1))
    # schroefjes
    for x, y in [(16.5, 27.5), (69.5, 27.5), (16.5, 60.5), (69.5, 60.5)]:
        s.append(("circle", x, y, 1.1, SCREW, 1))
    # etiket
    s.append(("rrect", 18, 28, 50, 25, 2.5, LABEL, 1))
    # regenboogstrepen
    for i, c in enumerate(RAINBOW):
        s.append(("rect", 18, 30.5 + i * 1.5, 50, 1.5, c, 1))
    # venster met band
    s.append(("rrect", 27, 39.5, 32, 11, 5.5, WINDOW, 1))
    s.append(("rect", 35, 48.2, 16, 0.9, TAPE, 1))
    # spoelen
    for cx in (34.5, 51.5):
        s.append(("circle", cx, 45, 4.0, TAPE, 1))
        s.append(("circle", cx, 45, 2.9, REEL, 1))
        s.append(("circle", cx, 45, 1.5, WINDOW, 1))
    # onderkant met koppen
    s.append(("poly", [(26, 64), (30.5, 56.5), (55.5, 56.5), (60, 64)], BODY_DARK, 1))
    s.append(("circle", 35.5, 60.5, 1.4, WINDOW, 1))
    s.append(("circle", 50.5, 60.5, 1.4, WINDOW, 1))
    s.append(("rect", 41, 59.3, 4, 2.4, WINDOW, 1))
    return s


def leaf_path():
    # Zelfde omtrek als de Sailfish-template (r = 42.7, hoek rechtsboven r = 1.42)
    return ("M84.277,0.3H43C19.417,0.3,0.3,19.417,0.3,43c0,23.582,19.117,42.7,42.7,42.7"
            "S85.7,66.582,85.7,43V1.723C85.7,0.937,85.063,0.3,84.277,0.3z")


def write_svg(path):
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<svg xmlns="http://www.w3.org/2000/svg" width="86" height="86" viewBox="0 0 86 86">',
           '<defs><linearGradient id="bg" gradientUnits="userSpaceOnUse" x1="12.8" y1="73.2" x2="85.3" y2="0.7">',
           '<stop offset="0" stop-color="%s"/><stop offset="1" stop-color="%s"/>' % (BG_A, BG_B),
           '</linearGradient></defs>',
           '<path fill="url(#bg)" d="%s"/>' % leaf_path()]
    for sh in shapes():
        kind = sh[0]
        fill, op = sh[-2], sh[-1]
        o = '' if op == 1 else ' opacity="%g"' % op
        if kind == "rrect":
            _, x, y, w, h, r = sh[:6]
            out.append('<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s"%s/>' % (x, y, w, h, r, fill, o))
        elif kind == "rect":
            _, x, y, w, h = sh[:5]
            out.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"%s/>' % (x, y, w, h, fill, o))
        elif kind == "circle":
            _, cx, cy, r = sh[:4]
            out.append('<circle cx="%g" cy="%g" r="%g" fill="%s"%s/>' % (cx, cy, r, fill, o))
        elif kind == "poly":
            pts = " ".join("%g,%g" % p for p in sh[1])
            out.append('<polygon points="%s" fill="%s"%s/>' % (pts, fill, o))
    out.append('</svg>')
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")


def hex_rgb(c):
    c = c.lstrip("#")
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


def render(size, ss=8):
    big = size * ss
    k = big / 86.0
    # achtergrond: verloop langs de diagonaal, gemaskeerd met de bladvorm
    a, b = hex_rgb(BG_A), hex_rgb(BG_B)
    grad = Image.new("RGBA", (big, big))
    px = grad.load()
    x1, y1, x2, y2 = 12.8 * k, 73.2 * k, 85.3 * k, 0.7 * k
    dx, dy = x2 - x1, y2 - y1
    ln = dx * dx + dy * dy
    row = []
    for i in range(2 * big):
        t = max(0.0, min(1.0, i / (2.0 * big)))
        row.append(tuple(int(round(a[j] + (b[j] - a[j]) * t)) for j in range(3)) + (255,))
    for y in range(big):
        for x in range(big):
            t = ((x - x1) * dx + (y - y1) * dy) / ln
            t = max(0.0, min(1.0, t))
            px[x, y] = row[int(t * (2 * big - 1))]
    mask = Image.new("L", (big, big), 0)
    md = ImageDraw.Draw(mask)
    md.ellipse([0.3 * k, 0.3 * k, 85.7 * k, 85.7 * k], fill=255)
    md.rectangle([43 * k, 0.3 * k, 85.7 * k, 43 * k], fill=255)
    corner = Image.new("L", (big, big), 0)
    ImageDraw.Draw(corner).rounded_rectangle([0.3 * k, 0.3 * k, 85.7 * k, 85.7 * k], radius=1.42 * k, fill=255)
    mask = Image.composite(mask, Image.new("L", (big, big), 0), corner)
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    img.paste(grad, (0, 0), mask)

    for sh in shapes():
        kind = sh[0]
        fill, op = sh[-2], sh[-1]
        col = hex_rgb(fill) + (int(round(255 * op)),)
        layer = Image.new("RGBA", (big, big), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        if kind == "rrect":
            _, x, y, w, h, r = sh[:6]
            d.rounded_rectangle([x * k, y * k, (x + w) * k, (y + h) * k], radius=r * k, fill=col)
        elif kind == "rect":
            _, x, y, w, h = sh[:5]
            d.rectangle([x * k, y * k, (x + w) * k - 1, (y + h) * k - 1], fill=col)
        elif kind == "circle":
            _, cx, cy, r = sh[:4]
            d.ellipse([(cx - r) * k, (cy - r) * k, (cx + r) * k, (cy + r) * k], fill=col)
        elif kind == "poly":
            d.polygon([(x * k, y * k) for x, y in sh[1]], fill=col)
        if kind in ("rect",) and sh[1] == 18:
            # regenboogstrepen alleen binnen het etiket (afgeronde hoeken)
            clip = Image.new("L", (big, big), 0)
            ImageDraw.Draw(clip).rounded_rectangle([18 * k, 28 * k, 68 * k, 53 * k], radius=2.5 * k, fill=255)
            layer.putalpha(Image.composite(layer.getchannel("A"), Image.new("L", (big, big), 0), clip))
        img.alpha_composite(layer)
    return img.resize((size, size), Image.LANCZOS)


if __name__ == "__main__":
    write_svg(os.path.join(HERE, "harbour-retrotunes.svg"))
    for s in SIZES:
        d = os.path.join(HERE, "%dx%d" % (s, s))
        os.makedirs(d, exist_ok=True)
        render(s).save(os.path.join(d, "harbour-retrotunes.png"), optimize=True)
        print("ok", s)
