"""panel_paint.py - what is printed on Rewindz: dark ink on brushed aluminium (3x screen pixels), the key caps and the cassette.

    python tools/panel_paint.py     writes tools/chassis/print_<page>.png, key_<name>.png and cassette.png

Uses gc_mark.stamp for the Greasy.wtf logo (never text).
"""
import math
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "hand": "SedgwickAve-Regular.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=G.INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title):
    """a printed line along the top of the plate, broken by the column's name"""
    x0, y0, x1, y1 = box
    f = font(19)
    w = sum(f.getlength(c) for c in title) / S + 3.0 * (len(title) - 1)
    m, y, cx = 8, y0 + 15, (x0 + x1) / 2.0
    ln = int(1.4 * S)
    d.line([(x0 + m + 16) * S, y * S, (cx - w / 2 - 12) * S, y * S], fill=G.RULE, width=ln)
    d.line([(cx + w / 2 + 12) * S, y * S, (x1 - m - 16) * S, y * S], fill=G.RULE, width=ln)
    text(d, cx, y, title, 19, G.INK, "mm", 3.0)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or 2 <= steps <= 12
        centre = bipolar and n % 2 == 1 and i == n // 2
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + 5, r + (13 if centre else 12 if major else 9.5))]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=G.RED if centre else G.INK if major else G.SOFT,
               width=int((3.0 if centre else 2.0 if major else 1.4) * S))


def brushed(tone, seed, amount):
    """aluminium, brushed from side to side: long thin streaks of different lengths, and a slow sheen"""
    rng = np.random.default_rng(seed)
    h, w = G.H * S, G.W * S
    im = np.zeros((h, w), np.float32)
    for length, gain in ((900, 1.0), (220, .75), (60, .45)):
        n = w // length + 3
        q = (rng.random((h, n)) * 255).astype(np.uint8)
        im += gain * (np.asarray(Image.fromarray(q).resize((w, h), Image.BICUBIC), np.float32) - 127)
    x = np.linspace(0, 1, w, dtype=np.float32)
    sheen = 7 * np.sin(x * 6.0 + .6) + 5 * np.sin(x * 14.0 + 2)
    out = np.array(tone, np.float32)[None, None] + (im * amount + sheen[None])[..., None]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def leaning(im, x, y, s, size, fill, lean=.22):
    """the name on the front, leaning forward the way they did in 1989"""
    f = font(size, "black")
    w, h = int(f.getlength(s) + 30 * S), int(size * S * 1.5)
    lay = Image.new("L", (w, h), 0)
    ImageDraw.Draw(lay).text((6 * S, h // 2), s, font=f, fill=255, anchor="lm")
    lay = lay.transform((w, h), Image.AFFINE, (1, lean, -lean * h * .5, 0, 1, 0), Image.BICUBIC)
    im.paste(Image.new("RGB", (w, h), fill), (int(x * S), int(y * S - h / 2)), lay)
    return f.getlength(s) / S


def header(im, d, page):
    gc_mark.stamp(im, 60 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, G.INK)
    x = 176 + leaning(im, 176, G.HEADER_Y - 1, "REWINDZ", 36, G.INK) + 26
    x += 18 + text(d, x, G.HEADER_Y + 1, G.SUBTITLE[page], 23, G.SOFT, "lm", 0.4, "medium")
    end = G.POWER[0] - 22
    f = font(22)
    text(d, end, G.HEADER_Y, page, 22, G.INK, "rm", 3.2)
    end -= sum(f.getlength(c) for c in page) / S + 3.2 * (len(page) - 1) + 18
    for n, c in enumerate((G.INK, G.INK, G.RED)):                             # three pinstripes, the last one red
        y = G.HEADER_Y - 6 + 6 * n
        d.rectangle([x * S, y * S, end * S, (y + 2.2) * S], fill=c)


def paint(page, ground, plate):
    im = ground.copy()
    for x0, y0, x1, y1 in G.plates(page):
        q = tuple(int(v * S) for v in (x0 - 4, y0 - 4, x1 + 4, y1 + 4))
        im.paste(plate.crop(q), q[:2])
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for caption, box, cells in G.columns(page):
        frame(d, box, caption)
        for i, cell in cells:
            p = G.parts(cell)
            par = panel.params[i]
            scale(d, p["knob"][0], p["knob"][1], par[3] == -par[4] and par[6] == "float", len(par[7]) if par[6] == "choice" else 0)
            text(d, p["name"][0], p["name"][1], G.short(i, page, caption), 22, G.INK, "lm", 1.0)
    for box, title, x, y, lines in G.notes(page):
        if box:
            frame(d, box, title)
        for line in lines:
            text(d, x, y, line, 23, G.SOFT, "lm", 0.2, "medium")
            y += 31 if line else 16
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()), compress_level=1)


def glyph(d, name, cx, cy, ink, big=1.3):
    def poly(*pts):
        d.polygon([((cx + big * a) * S, (cy + big * b) * S) for a, b in pts], fill=ink)

    def arrow(x, q, size=12):
        poly((x - q * size * .62, -size), (x + q * size * .62, 0), (x - q * size * .62, size))
    if name == "kstop":
        poly((-11, -11), (11, -11), (11, 11), (-11, 11))
    elif name == "kpause":
        poly((-11, -12), (-4, -12), (-4, 12), (-11, 12))
        poly((4, -12), (11, -12), (11, 12), (4, 12))
    elif name == "krew":
        arrow(-8, -1)
        arrow(8, -1)
    elif name == "kff":
        arrow(-8, 1)
        arrow(8, 1)
    elif name == "kslow":
        poly((-13, -12), (-8, -12), (-8, 12), (-13, 12))
        arrow(4, 1)
    elif name == "krev":
        arrow(-2, -1, 13)


def key_print(name, box):
    w, h = box[2] - box[0], box[3] - box[1]
    im = Image.new("RGB", (w * S, h * S), G.BLACK if name == "power" else G.KEYCAP)
    d = ImageDraw.Draw(im)
    cx = w / 2.0
    if name == "power":
        r, y = 9, 18
        d.arc([(cx - r) * S, (y - r) * S, (cx + r) * S, (y + r) * S], -50, 230, fill=G.IVORY, width=int(2.6 * S))
        d.line([cx * S, (y - r - 2) * S, cx * S, (y - 1) * S], fill=G.IVORY, width=int(2.6 * S))
        text(d, cx, h - 13, "POWER", 15, G.IVORY, "mm", 0.6)
    else:
        d.rounded_rectangle([(cx - 24) * S, 13 * S, (cx + 24) * S, 19 * S], 3 * S, fill=(92, 40, 36))     # the lamp, out
        glyph(d, name, cx, h * .50, G.INK)
        text(d, cx, h - 21, G.KEY_TEXT[name], 22, G.INK, "mm", 1.0)
    im.save(os.path.join(OUT, "key_%s.png" % name))


def cassette():
    """the front of the tape: black, ribbed, with a paper label somebody has written on"""
    x0, y0, x1, y1 = G.CASSETTE
    w, h = x1 - x0, y1 - y0
    k = 4
    im = Image.new("RGB", (w * k, h * k), (15, 15, 17))
    rng = np.random.default_rng(4)
    a = np.asarray(im, np.float32) + (rng.random((h * k, w * k, 1)) - .5) * 9
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for n in range(9):                                                         # ribs for the thumb
        d.rectangle([(20 + n * 6) * k, 8 * k, (22.5 + n * 6) * k, 22 * k], fill=(5, 5, 6))
        d.rectangle([(w - 74 + n * 6) * k, 8 * k, (w - 71.5 + n * 6) * k, 22 * k], fill=(5, 5, 6))
    cx, ly0, ly1 = w / 2.0, 26, 166
    lx0, lx1 = cx - 27, cx + 27
    d.rounded_rectangle([lx0 * k, ly0 * k, lx1 * k, ly1 * k], 3 * k, fill=(226, 220, 202))
    for n, c in enumerate(((44, 128, 124), (228, 164, 60), (206, 70, 50))):
        d.rectangle([(lx0 + 5 + n * 6) * k, ly0 * k, (lx0 + 9.4 + n * 6) * k, ly1 * k], fill=c)
    strip = Image.new("RGBA", (int((ly1 - ly0) * k), int(28 * k)), (0, 0, 0, 0))
    f = ImageFont.truetype(os.path.join(HERE, "fonts", "SedgwickAve-Regular.ttf"), 22 * k)
    ImageDraw.Draw(strip).text((strip.width // 2, strip.height // 2), "do not erase!", font=f, fill=(34, 44, 110, 255), anchor="mm")
    strip = strip.rotate(90, expand=True)
    im.paste(strip, (int((lx1 - 30) * k), int(ly0 * k)), strip)
    im.save(os.path.join(OUT, "cassette.png"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    ground, plate = brushed(G.CASE, 8, .050), brushed(G.PLATE, 9, .040)
    with ThreadPoolExecutor(4) as ex:
        list(ex.map(lambda p: paint(p, ground, plate), G.PAGES))
    for name, box in G.keys("DECK").items():
        key_print(name, box)
    cassette()
    print("print: %d pages" % len(G.PAGES))
