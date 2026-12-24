"""What moves on Rewindz's front: the reels, the level meters, the lamps; and the picture for the previews."""
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent


@lru_cache(None)
def font(size, kind="bold"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


def reels():
    """the cassette behind its window, 24 pictures from Blender (render_plates.py), with a streak of room light on the glass"""
    out = []
    w, h = G.CASSETTE[2] - G.CASSETTE[0], G.CASSETTE[3] - G.CASSETTE[1]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    u = (x + y * .55) / w
    glare = 15 * np.exp(-((u - .30) / .055) ** 2) + 9 * np.exp(-((u - .43) / .020) ** 2) + 6 * (1 - y / h)
    for f in range(panel.REEL):
        a = np.asarray(Image.open(HERE / "chassis/reels" / ("%02d.png" % f)).convert("RGB").resize((w, h), Image.LANCZOS), np.float32)
        out.append(Image.fromarray(np.clip(a + glare[..., None] * np.array((.92, .97, 1), np.float32), 0, 255).astype(np.uint8)).convert("RGBA"))
    return strip(out)


def glow(im, radius, gain=1.0):
    b = im.filter(ImageFilter.GaussianBlur(radius))
    if gain != 1.0:
        b.putalpha(b.getchannel("A").point(lambda v: min(255, int(v * gain))))
    b.alpha_composite(im)
    return b


def meter():
    """twelve bars of the fluorescent display: teal, the last ones red"""
    w, h = G.METER
    s, out = 3, []
    for f in range(panel.METER):
        im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        step = w / (panel.METER - 1)
        for n in range(panel.METER - 1):
            on = n < f
            c = (255, 96, 72, 255) if n > 9 else G.TEAL + (255,)
            dark = (66, 26, 24, 255) if n > 9 else G.DIMTEAL + (255,)
            d.rectangle([(n * step + 1) * s, 2 * s, ((n + 1) * step - 4) * s, (h - 2) * s], fill=c if on else dark)
        out.append(im.resize((w, h), Image.LANCZOS))
    return strip(out)


def move_lamps():
    """the lamps above the six key symbols, one picture for every move (0 = playing, all dark): the whole key field, lit from the parameter"""
    x0, y0 = G.KEY_X[0], G.KEY_Y[0]
    w, h = G.KEY_X[2] + G.KEY_W - x0, 24
    s, rows = 3, []
    for row in range(2):
        out = []
        for m in range(len(panel.MOVES)):
            im = Image.new("RGBA", (w * s, h * s), (255, 70, 48, 0))
            if m and (m - 1) // 3 == row:
                cx = G.KEY_X[(m - 1) % 3] - x0 + G.KEY_W / 2
                ImageDraw.Draw(im).rounded_rectangle([(cx - 25) * s, 7 * s, (cx + 25) * s, 15 * s], 4 * s, fill=(255, 70, 48, 255))
                im = glow(im, 3.2 * s, 1.3)
                ImageDraw.Draw(im).rounded_rectangle([(cx - 22) * s, 9 * s, (cx + 22) * s, 13 * s], 2 * s, fill=(255, 214, 190, 255))
            out.append(im.resize((w, h), Image.LANCZOS))
        rows.append(strip(out))
    return rows


def key_down(w, h):
    """a key that is held down: pushed in, its rim lit"""
    s = 3
    im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, w * s - 1, h * s - 1], 6 * s, fill=(8, 10, 14, 58))
    for n in range(5):
        d.rounded_rectangle([n * s, n * s, (w - n) * s - 1, (h - n) * s - 1], 6 * s, outline=(0, 0, 0, 120 - 22 * n), width=s)
    d.rounded_rectangle([2 * s, 2 * s, (w - 2) * s, (h - 2) * s], 5 * s, outline=(255, 84, 58, 235), width=2 * s)
    return im.resize((w, h), Image.LANCZOS)


def power_on(w, h):
    s = 3
    im = Image.new("RGBA", (w * s, h * s), G.TEAL + (0,))
    d = ImageDraw.Draw(im)
    cx, y, r = w / 2, 18 - 3, 9
    d.arc([(cx - r) * s, (y - r) * s, (cx + r) * s, (y + r) * s], -50, 230, fill=G.TEAL + (255,), width=int(2.8 * s))
    d.line([cx * s, (y - r - 2) * s, cx * s, (y - 1) * s], fill=G.TEAL + (255,), width=int(2.8 * s))
    return glow(im, 2.6 * s, 1.4).resize((w, h), Image.LANCZOS)


def step_lamp(n):
    """the lamp of step n: 17 pictures, lit in one of them"""
    size, s, out = 22, 4, []
    for f in range(17):
        im = Image.new("RGBA", (size * s, size * s), (255, 70, 48, 0))
        d = ImageDraw.Draw(im)
        box = [5 * s, 5 * s, 17 * s, 17 * s]
        if f == n:
            d.ellipse(box, fill=(255, 70, 48, 255))
            im = glow(im, 2.6 * s, 1.4)
            ImageDraw.Draw(im).ellipse([8 * s, 8 * s, 14 * s, 14 * s], fill=(255, 220, 200, 255))
        else:
            d.ellipse(box, fill=(84, 34, 32, 255), outline=(36, 38, 42, 255), width=int(1.6 * s))
        out.append(im.resize((size, size), Image.LANCZOS))
    return strip(out)
