"""panel_geom.py - where everything sits on Rewindz's pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py.

The camera is orthographic and tilted TILT degrees: a rectangle on the panel stays a rectangle on the screen, and things
that stand up shift upwards by height * sin(TILT) * PPU pixels.

The instrument: the front of a good video deck from 1989. Brushed silver, black glass with a cassette behind it, a teal
fluorescent display, black keys and black knobs with a white line. One red thing: the lamp that says it is recording.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
ST, CT = math.sin(math.radians(TILT)), math.cos(math.radians(TILT))
PANEL_Z = 0.42
PLATE_Z = 0.03
CHEEK = 34
KNOB = (0.33, 0.34)
CAP = 0.78
SWEEP = 270.0

HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42

CASE = (158, 160, 163)            # brushed aluminium
PLATE = (172, 174, 177)           # the raised plates
INK = (22, 24, 28)
SOFT = (50, 53, 60)
RULE = (98, 101, 106)
BLACK = (24, 25, 28)
KEYCAP = (176, 178, 181)          # the transport keys: the same aluminium
IVORY = (232, 230, 222)           # print on black
TEAL = (112, 240, 218)            # live text on the display
DIMTEAL = (22, 62, 60)
RED = (214, 44, 36)
POWER = (1172, 6, 1236, 58)


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return {"DECK": (470, 250, 8)}.get(page, (44, 292, 8))


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 11, y0 + 56 + WIN_H))


# ---- DECK: the cassette behind its window, the display, six keys -------------------------------------------------------------
DECK_FRAME = (44, COL_TOP, 462, COL_BOT)
CASSETTE = (62, 78, 444, 262)                 # 382 x 184
DISPLAY = (62, 280, 444, 364)
STATE = (74, 284, 262, 326)
COUNT = (268, 284, 434, 326)
METERS = ((94, 331), (94, 346))               # left, right: a strip of lamps
METER = (336, 10)
KEY_W, KEY_H, KEY_X, KEY_Y = 122, 112, (62, 192, 322), (380, 500)
HUBS = ((62 + 92, 78 + 95), (62 + 290, 78 + 95))      # the two reels, screen pixels
HUB_WIN = 62                                  # half the size of their windows

KEY_TEXT = {"kstop": "STOP", "kpause": "PAUSE", "krew": "REWIND", "kff": "F.FWD", "kslow": "SLOW", "krev": "REVERSE", "power": "POWER"}


def keys(page):
    if page == "BENT":
        return {}
    out = {"power": POWER}
    if page == "DECK":
        for n, k in enumerate(panel.KEYS):
            x, y = KEY_X[n % 3], KEY_Y[n // 3]
            out[k] = (x, y, x + KEY_W, y + KEY_H)
    return out


PAGES = [t[0] for t in panel.TABS if t[0] != "BENT"]
SUBTITLE = {
    "DECK": "video deck and tape machines",
    "TAPE": "how it is recorded, and on what",
    "MOTOR": "everything that turns, and what it says",
    "FAULTS": "what can go wrong with a tape",
    "MOVES": "what the transport keys do",
    "PROGRAM": "sixteen steps for the timer",
    "SPACE": "a second deck, tape echo and a room",
}

# (column, row or None for a whole column, lines; the first is the title of a whole column)
NOTES = {
    "FAULTS": [(3, None, ["READ ME", "Tracking: noise where the", "heads leave the track.", "", "Tear: the top of every", "picture bends.", "",
                          "Drops: the tape lifts off.", "Highs go first.", "", "Ghost: what was on this", "tape before.", "", "Layers: record over it", "again and again."])],
    "MOTOR": [(3, 3, ["Wear on DECK turns all", "of these faults up", "or down together."])],
}
STRIPPED = {}
PREFIX = {"ECHO": "Echo ", "ROOM": "Room "}
NAMES = {"nr": "NOISE RED.", "output": "OUTPUT", "room": "ROOM", "echo": "ECHO"}


def short(i, page="", caption=""):
    pid, name = panel.params[i][:2]
    if pid in NAMES:
        return NAMES[pid]
    pre = PREFIX.get(caption, "\0")
    return (name[len(pre):] if name.startswith(pre) else name).upper()


def columns(page):
    """[(caption, frame, [(parameter, cell)])]"""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    return [q for _, _, col in columns(page) for q in col]


def notes(page):
    """[(frame or None, title, x, y, lines)]"""
    x0, w, gap = columns_x(page)
    n = len(panel.pages[page])
    out = []
    for c, row, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, COL_TOP, x + w, COL_BOT), lines[0], x + 20, COL_TOP + 56, lines[1:]))
        else:
            out.append((None, None, x + 20, ROW0 + PITCH * row + 24, lines))
    return out


def plates(page):
    return [box for _, box, _ in columns(page)] + [n[0] for n in notes(page) if n[0]]


def step_lamp(cell):
    """the little lamp of a step on PROGRAM"""
    return (cell[2] - 24, cell[1] + 36)
