"""bent_spec.py - Rewindz's BENT page: the servo and audio board of the video deck after a circuit bender got to it (drawn
by tools/bent_board.py, the family's shared board; this file only says what is on Rewindz's board).

The board as we imagine it: the servo chip that keeps the drum in step (U1) with its crystal (Y1), the two head
preamplifiers (U2), the field store (U3), the FM audio decoder (U4) and the sync separator (U5). The bends:
  SERVO      a finger on the speed loop                      -> the motor hunts for its own speed
  DEAD HEAD  one of the two heads unplugged                  -> every other field is missing
  SHUFFLE    address lines of the field store crossed        -> fields come back out of order
  COMB       a delay line wired back onto itself             -> the sound rings like a pipe
  OVERMOD    the FM deviation trimmed far past its channel   -> loud sounds fold back
  SYNC LEAK  the sync pulses bodged into the audio           -> everything saws at the field rate
  FIELD      three jumpers: STOCK / LONG / SHORT             -> how long a field is for the bends
  BEND       the toggle that switches all of it in (down = the stock deck)
Bluescreen solder mask, a hamster running in a tape reel in the copper, REV GC-113.

Q-Links in COLUMNS (the house direction): left Servo, Dead Head, Shuffle, Comb; right Overmod, Sync Leak, Field, BEND.
The layout, the mask and the mascot are registered here at import, so bent_board.py stays identical to the master.
"""
import math

import bent_board as bb

bb.MASKS.setdefault("bluescreen", dict(sub=(8, 14, 78), pour=(24, 40, 172), hi=(36, 56, 198), hi2=(70, 94, 226),
                                       hatch=(58, 80, 212), panel=(8, 12, 54), line=(232, 238, 255), dim=(206, 216, 244),
                                       edge=(4, 8, 40), bevel=(84, 108, 232)))

_mascot_mask = bb.mascot_mask


def _hamster_mask(kind, x, y, s=1.0):
    """A hamster running flat out in a tape reel, the tape coming off behind it."""
    if kind != "reel hamster":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    def ell(cx, cy, rx, ry, fill=255):
        ax, ay = T(cx, cy)
        bb._ell(d, ax, ay, rx * s, ry * s, fill)

    def poly(points, fill=255):
        d.polygon(bb.pts([T(*q) for q in points]), fill=fill)

    # the reel: a rim, six teeth on it, and the tape running off
    ell(130, 140, 132, 132)
    ell(130, 140, 112, 112, 0)
    for k in range(6):
        a = math.tau * k / 6 + .25
        ux, uy = math.cos(a), math.sin(a)
        poly([(130 + 118 * ux - 8 * uy, 140 + 118 * uy + 8 * ux), (130 + 100 * ux - 6 * uy, 140 + 100 * uy + 6 * ux),
              (130 + 100 * ux + 6 * uy, 140 + 100 * uy - 6 * ux), (130 + 118 * ux + 8 * uy, 140 + 118 * uy - 8 * ux)])
    extras.append((bb.bezier(T(20, 214), T(-50, 262), T(-70, 230), T(-120, 276), 40), 5.0))
    extras.append((bb.bezier(T(28, 226), T(-44, 276), T(-62, 246), T(-112, 290), 40), 2.0))
    # the runner: round body, big cheek, ears, legs spread wide
    ell(118, 168, 56, 38)
    ell(172, 146, 36, 31)
    ell(190, 158, 22, 17)
    ell(152, 118, 11, 13)
    ell(178, 113, 11, 13)
    ell(152, 119, 5, 7, 0)
    ell(178, 114, 5, 7, 0)
    ell(184, 140, 5.5, 6.5, 0)
    dots.append((*T(185.5, 138), 1.8 * s))
    ell(209, 151, 4.5, 3.5, 0)
    poly([(198, 166), (208, 166), (203, 174)], 0)                       # two teeth
    poly([(64, 160), (46, 148), (52, 166)])                             # not much of a tail
    for pts_ in ([(140, 192), (186, 208), (206, 222), (198, 230), (176, 218), (128, 204)],
                 [(152, 186), (196, 186), (216, 194), (212, 203), (190, 198), (146, 200)],
                 [(92, 194), (62, 218), (38, 220), (40, 230), (70, 230), (108, 206)],
                 [(76, 180), (44, 196), (30, 192), (28, 201), (48, 208), (90, 198)]):
        poly(pts_)
    ell(128, 178, 26, 14, 0)                                            # the pale belly
    for k, yy in enumerate((128, 146, 164)):                            # speed
        extras.append(([T(22 + 6 * k, yy), T(50 + 6 * k, yy)], 2.6))
    return m, extras, dots


bb.mascot_mask = _hamster_mask

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    """The two Q-Link banks as columns, top to bottom (parameter names)."""
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


Y1 = (428, 104)          # the colour crystal, which the servo counts
U1 = (590, 104)          # the drum and capstan servo (SERVO)
U5 = (846, 212)          # sync separator (SYNC LEAK)
U2 = (452, 300)          # head preamplifiers (DEAD HEAD)
JMP = (846, 350)         # FIELD jumpers
U3 = (508, 468)          # the field store (SHUFFLE)
U4 = (800, 440)          # FM audio decoder (OVERMOD)
VR = (862, 96)          # the deviation trimpot


def parts(d, lyr):
    _ = lyr
    bb.crystal(d, Y1[0], Y1[1], "4.433", w=64, h=24)
    bb.silk_text(d, (Y1[0] - 40, Y1[1] + 18), "Y1  COLOUR", 12)
    bb.dip(d, U1[0], U1[1], 20, 180, 58, ["SERVO", "DRUM+CAPSTAN"], print_size=13)
    bb.silk_text(d, (U1[0] - 90, U1[1] - 50), "U1", 14)
    bb.dip(d, U5[0], U5[1], 8, 74, 46, ["SYNC"], print_size=12)
    bb.silk_text(d, (U5[0] - 38, U5[1] + 32), "U5  SYNC SEP", 12)
    bb.trimpot(d, VR[0], VR[1], 26, 150)
    bb.silk_text(d, (VR[0] - 20, VR[1] + 20), "VR2  DEV", 12)
    bb.dip(d, U2[0], U2[1], 14, 124, 52, ["HEAD AMP", "A / B"], print_size=12)
    bb.silk_text(d, (U2[0] - 62, U2[1] - 48), "U2", 14)
    for k in range(3):
        bb.silk_rect(d, (JMP[0] - 34 + k * 34 - 12, JMP[1] - 10, JMP[0] - 34 + k * 34 + 12, JMP[1] + 10), r=3)
    bb.silk_text(d, (JMP[0] - 50, JMP[1] + 16), "JP1  FIELD", 12)
    bb.dip(d, U3[0], U3[1], 20, 180, 56, ["FIELD STORE", "256K x 4"], print_size=13)
    bb.silk_text(d, (U3[0] - 90, U3[1] - 50), "U3", 14)
    bb.dip(d, U4[0], U4[1], 16, 140, 54, ["FM AUDIO"], print_size=13)
    bb.silk_text(d, (U4[0] - 70, U4[1] + 36), "U4  HI-FI", 12)
    bb.electrolytic(d, 774, 66, 15, "C9 220u")
    bb.film_box(d, 720, 58, 34, 18, "47n")
    bb.silk_text(d, (712, 76), "C4", 12)
    bb.resistor(d, 370, 440, 556)
    bb.silk_text(d, (398, 528), "R7", 13)


def _left(name, k, to):
    return dict(kind="knob", param=name, name=name, pad_dx=LPAD, to=to, path=bb.route_hv(lpad(k), to))


def _right(name, k, to):
    return dict(kind="knob", param=name, name=name, pad_dx=RPAD, to=to, path=bb.route_hv(rpad(k), to))


SPEC = dict(
    mask="bluescreen",
    title="REWINDZ",
    rev="REV GC-113",
    mascot=("reel hamster", 588, 190, 0.70),
    seed=113,
    top=[_left("Servo", 0, (U1[0] - 70, U1[1] + 28)), _left("Dead Head", 1, (U2[0] - 50, U2[1] - 26)),
         _left("Shuffle", 2, (U3[0] - 76, U3[1] - 28)), _left("Comb", 3, (430, 556))],
    bottom=[_right("Overmod", 0, (VR[0] + 14, VR[1] - 10)), _right("Sync Leak", 1, (U5[0] + 34, U5[1] - 24)),
            dict(kind="seg", param="Field", name="Field", options=["Stock", "Long", "Short"]),
            dict(kind="toggle", param="Bend", name="BEND")],
    traces=[
        [(Y1[0] + 34, Y1[1]), (U1[0] - 92, U1[1])],
        [(U1[0] + 92, U1[1]), (U5[0] - 38, U5[1] - 10)],
        [(U1[0] - 60, U1[1] + 30), (U2[0] + 30, U2[1] - 28)],
        [(U2[0], U2[1] + 28), (U3[0] - 40, U3[1] - 28)],
        [(U3[0] + 92, U3[1]), (U4[0] - 72, U4[1])],
        [(U4[0] + 20, U4[1] - 28), (JMP[0], JMP[1] + 12)],
    ],
    parts=parts,
    tape=[(364, 420, 70, 20, -8, 113)],
    wires=[
        ((U5[0] - 24, U5[1] + 26), (790, 280), (780, 350), (U4[0] - 30, U4[1] - 28), (240, 200, 40)),            # SYNC LEAK
        ((U3[0] + 40, U3[1] - 28), (600, 414), (660, 414), (U3[0] + 76, U3[1] - 28), (60, 220, 120)),          # SHUFFLE
        ((U4[0] - 60, U4[1] + 28), (720, 530), (660, 530), (U4[0] + 40, U4[1] + 28), (226, 60, 60)),           # COMB
    ],
    leads=[((U2[0] - 30, U2[1] + 28), (U2[0] + 40, U2[1] - 28), 20, 160, (220, 40, 40), 50)],                    # DEAD HEAD
    glue=[(Y1[0], Y1[1], 40, 22)],
    kapton=[(U4[0] + 30, U4[1] + 4, 60, 14, -6, 21)],
    sticker=(884, 292),
    notes=[
        (350, 192, "finger here = SERVO", 18, -3),
        (366, 360, "unplug B = DEAD HEAD", 18, 2),
        (562, 398, "A3 <-> A7 = SHUFFLE", 17, -2),
        (640, 540, "output into input = COMB", 18, 2),
        (566, 176, "run!", 24, -5),
        (858, 508, "press play", 20, -5),
    ],
    arrows=[[(900, 560), (920, 552), (944, 540)]],
    skulls=[(1150, 120, 10)],
    stars=[(356, 256)],
    tag=(862, 400),
    legend=(540, 578),
)

PRODUCT = "Rewindz"
TABS = ["DECK", "TAPE", "FAULTS", "MOVES", "SPACE", "BENT"]
ACTIVE = 5
DEMO = {"Servo": (0.5, "50 %"), "Dead Head": (0.0, "Off"), "Shuffle": (0.6, "60 %"), "Comb": (0.3, "30 %"),
        "Overmod": (0.35, "35 %"), "Sync Leak": (0.2, "20 %"), "Field": (0, ""), "Bend": (1, "")}
