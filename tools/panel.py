"""One ordered contract for Rewindz: the parameter list (order and ids are permanent once released), which page and Q-Link
column each parameter is on, and src/rw_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/rw_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION = "0.1.0"
UID = "Rwdz"
DESCRIPTION = (
    "A video deck and a drawer full of tape machines that nobody has serviced since 1991. Eighteen machines from studio reel to "
    "toy camera, real tape saturation with bias, wow, flutter, dropouts, chewed tape, tracking errors, dubs of dubs, a second "
    "deck, tape echo and room. The transport is playable: stop, pause, rewind, fast forward, slow and reverse in time with the "
    "song, by hand, by chance or from a sixteen step timer. One Wear knob takes it all from new to ruined."
)
root = pathlib.Path(__file__).resolve().parents[1]

METER = 13           # pictures of a level meter
REEL = 24            # pictures of the tape in its window

# permanent orders: append only
MACHINES = ["Studio Reel", "Home Reel", "Chrome Deck", "Ferric Deck", "Four Track", "Boombox", "Pocket Player", "Eight Track",
            "Micro Recorder", "Answer Phone", "VHS Hi-Fi", "VHS SP", "VHS LP", "VHS EP", "Camcorder", "8 mm PCM", "Toy Camera",
            "Projector"]
STOCK = ["Ferric", "Chrome", "Metal", "Bargain", "Baked"]
SPEAKER = ["Off", "TV Set", "Viewfinder", "Boombox", "Car Door", "Telephone", "Baby Phone", "Next Room"]
STEREO = ["Wide", "Machine", "Mono"]
WHEN = ["With Music", "In The Gaps", "Always"]
MAINS = ["60 Hz", "50 Hz"]
MOVES = ["Play", "Stop", "Pause", "Rewind", "Forward", "Slow", "Reverse"]
RETURN = ["Race Back", "Cut", "Next Beat", "Next Bar"]
CYCLE = ["1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars"]
LAND = ["Off", "1/16", "1/8", "1/4", "1 Bar"]
PAUSES = ["Field", "2 Fields", "1/64", "1/32", "1/16", "1/8", "1/4"]
SLOWS = ["3/4", "2/3", "1/2", "1/3", "1/4"]
EVERY = ["1/8", "1/4", "1/2", "1 Bar", "2 Bars"]
AUTOSET = ["Everything", "Stops", "Pauses", "Winding", "Slow", "Reverse", "Gentle"]
STEPLEN = ["1/32", "1/16", "1/8", "1/4", "1/2"]
MAGRATE = ["1/8", "1/4", "1/4 D", "1/2", "1 Bar", "2 Bars", "Drifting"]
LAYERLEN = ["1/4", "1/2", "1 Bar", "2 Bars", "4 Bars"]
ECHOS = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]
HEADS = ["One", "Two", "Three", "Side To Side"]
FIELD = ["Stock", "Long", "Short"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, dec)
refs = []       # (list, position, id) to fill in when every parameter exists


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def ref(*ids):
    """The same parameter shown on another page."""
    for id in ids:
        refs.append((slots, len(slots), id))
        slots.append(None)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts, 0)


# ---- parameter 0: the MPC nudges it on every load ---------------------------------------------------------------------
page("HOME")
col("HOME")
add("output", "Output", 0.0, -30.0, 12.0, "dB", dec=1)

# ---- DECK -------------------------------------------------------------------------------------------------------------
page("DECK")
col("MAIN")
choice("machine", "Machine", MACHINES, 11)
add("wear", "Wear", 100, 0, 200)
add("drive", "Drive", 6.0, 0.0, 30.0, "dB", dec=1)
add("mix", "Mix", 100)
col("MOTOR")
add("wow", "Wow", 30)
add("flutter", "Flutter", 25)
add("melt", "Melt", 0)
add("vari", "Varispeed", 0.0, -12.0, 12.0, "st", dec=2)
col("DAMAGE")
add("drops", "Dropouts", 15)
add("chew", "Chew", 0)
add("tracking", "Tracking", 0)
add("hiss", "Hiss", 26)

# ---- TAPE ------------------------------------------------------------------------------------------------------------------
page("TAPE")
col("RECORD HEAD")
ref("drive")
add("bias", "Bias", 0, -100, 100)
choice("stock", "Tape Stock", STOCK)
add("agc", "Auto Level", 0)
col("PLAY HEAD")
add("tone", "Tone", 0, -100, 100)
add("bump", "Head Bump", 100, 0, 200)
add("azimuth", "Azimuth", 0)
add("nr", "Noise Reduc", 0, -100, 100)
col("COPIES")
add("copies", "Copies", 1, 1, 8, "", "int")
add("pcm", "Converter", 0)
choice("speaker", "Speaker", SPEAKER)
choice("stereo", "Stereo", STEREO)
col("NOISE")
ref("hiss")
add("hum", "Hum", 0)
add("crackle", "Crackle", 0)
add("mech", "Mechanics", 15)
page("MOTOR")
col("WOBBLE")
ref("wow")
add("wowrate", "Wow Rate", 0.7, 0.1, 5.0, "Hz", "log", dec=2)
ref("flutter")
add("flutrate", "Flutter Rate", 7.0, 3.0, 24.0, "Hz", "log", dec=1)
col("SPEED")
ref("vari", "melt")
add("spread", "Side Drift", 20)
add("scrape", "Scrape", 15)
col("POWER")
add("sag", "Sag", 0)
add("sagtime", "Sag Time", 180, 30, 900, "ms", "log")
add("magnet", "Magnet", 0)
choice("magrate", "Magnet Rate", MAGRATE, 1)
col("NOISE")
choice("when", "Noise When", WHEN)
add("ntone", "Noise Tone", 0, -100, 100)
choice("mains", "Mains", MAINS)

# ---- FAULTS ----------------------------------------------------------------------------------------------------------------
page("FAULTS")
col("VIDEO")
ref("tracking")
add("buzz", "Head Buzz", 0)
add("snow", "Snow", 0)
add("tear", "Tear", 0)
col("CREASES")
ref("drops")
add("droplen", "Drop Length", 35)
add("dropdepth", "Drop Depth", 60)
ref("chew")
col("OLD TAPE")
add("ghost", "Ghost", 0)
add("sideb", "Side B", 0)
add("layers", "Layers", 0, 0, 95)
choice("layerlen", "Layer Length", LAYERLEN, 2)
# (the fourth column of FAULTS is printed help)

# ---- MOVES -----------------------------------------------------------------------------------------------------------------
page("MOVES")
col("TRANSPORT")
add("stoptime", "Stop Time", 700, 40, 4000, "ms", "log")
add("starttime", "Start Time", 350, 20, 3000, "ms", "log")
add("shuttle", "Wind Speed", 3.0, 1.0, 8.0, "x", dec=1)
choice("back", "Return", RETURN)
col("LOOPS")
choice("pausesize", "Pause Size", PAUSES, 4)
choice("slowspeed", "Slow Speed", SLOWS, 2)
choice("cycle", "Cycle", CYCLE, 4)
choice("land", "Start On", LAND)
col("CHANCE")
add("auto", "Chance", 0)
choice("autoevery", "Every", EVERY, 1)
choice("autolen", "For", CYCLE, 1)
choice("autoset", "Which", AUTOSET)
col("TIMER")
choice("timer", "Timer", ["Off", "On"])
choice("steplen", "Step", STEPLEN, 2)
add("steps", "Steps", 16, 1, 16, "", "int")
add("stepgate", "Gate", 100, 10, 100)
page("PROGRAM")
for c in range(4):
    col("STEPS %d TO %d" % (4 * c + 1, 4 * c + 4))
    for r in range(4):
        choice("step%02d" % (4 * c + r + 1), "Step %d" % (4 * c + r + 1), MOVES)

# ---- SPACE -----------------------------------------------------------------------------------------------------------------
page("SPACE")
col("SECOND DECK")
add("double", "Double", 0)
add("lag", "Lag", 12.0, 0.0, 120.0, "ms", dec=1)
add("sweep", "Sweep", 30)
add("sweeprate", "Sweep Rate", 0.25, 0.03, 6.0, "Hz", "log", dec=2)
col("ECHO")
add("echo", "Echo", 0)
choice("echotime", "Echo Time", ECHOS, 3)
add("echofb", "Echo Repeats", 40)
choice("heads", "Echo Heads", HEADS)
col("ROOM")
add("room", "Room", 0)
add("rsize", "Room Size", 45)
add("rtone", "Room Tone", 45)
add("rwobble", "Room Wobble", 40)
col("OUTPUT")
add("lowcut", "Low Cut", 0)
add("width", "Width", 100, 0, 200)
ref("mix", "output")

# ---- keys ------------------------------------------------------------------------------------------------------------------
page("KEYS")
col("KEYS")
add("power", "Power", 1, 0, 1, "", "bool")
KEYS = ["kstop", "kpause", "krew", "kff", "kslow", "krev"]               # in the order of MOVES
for k, name in zip(KEYS, ["Stop", "Pause", "Rewind", "Fast Forward", "Slow", "Reverse"]):
    add(k, name, 0, 0, 1, "", "bool")

# ---- BENT: inert while Bend is down ------------------------------------------------------------------------------------------
page("BENT")
col("LEFT")
add("b_servo", "Servo", 0)
add("b_head", "Dead Head", 0)
add("b_shuffle", "Shuffle", 0)
add("b_comb", "Comb", 0)
col("RIGHT")
add("b_over", "Overmod", 0)
add("b_leak", "Sync Leak", 0)
choice("b_field", "Field", FIELD)
add("b_bend", "Bend", 0, 0, 1, "", "bool")

# ---- displays ----------------------------------------------------------------------------------------------------------------
page("LIVE")
col("LIVE")
add("d_state", "State", 0, 0, 1, "", "bool")
add("d_count", "Counter", 0, 0, 1, "", "bool")
add("d_left", "Meter Left", 0, 0, METER - 1, "", "int")
add("d_right", "Meter Right", 0, 0, METER - 1, "", "int")
add("d_reel", "Reels", 0, 0, REEL - 1, "", "int")
add("d_move", "Move Lamp", 0, 0, len(MOVES) - 1, "", "int")
add("d_step", "Step Lamp", 0, 0, 16, "", "int")

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "duplicate id"
assert len({p[1] for p in params}) == len(params), "duplicate name"
for lst, pos, pid in refs:
    lst[pos] = ID[pid]
LIVE0 = ID["d_state"]        # from here: displays the plugin writes
BENT0 = ID["b_servo"]
assert params[0][0] == "output"
# (page, function key, sub page)
TABS = [("DECK", 0, 0), ("TAPE", 1, 0), ("MOTOR", 1, 1), ("FAULTS", 2, 0), ("MOVES", 3, 0), ("PROGRAM", 3, 1), ("SPACE", 4, 0), ("BENT", 5, 0)]


def generate():
    p = json.loads((root / "plugin.json").read_text(encoding="utf-8"))
    p.update(name="Rewindz", manufacturer="GreasyCratez", kind="effect", version=VERSION, uid=UID, shortName="REWINDZ",
             knobs=[dict(parameter=ID["wear"], label="Wear"), dict(parameter=ID["wow"], label="Wow"), dict(parameter=ID["mix"], label="Mix")],
             shiftKnobs=[dict(parameter=ID["machine"], label="Machine"), dict(parameter=ID["drive"], label="Drive"),
                         dict(parameter=ID["auto"], label="Chance")],
             file32="VST/rewindz-arm32.so", file64="VST/rewindz-arm64.so",
             url="https://greasy.wtf/cratez", description=DESCRIPTION, license="MIT")
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    consts = dict(kLive0="k" + params[LIVE0][0], kBent0="k" + params[BENT0][0], kMeter=METER, kReel=REEL, kMachines=len(MACHINES),
                  kStocks=len(STOCK), kSpeakers=len(SPEAKER))
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace rw {",
           "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int " + ", ".join("%s = %s" % kv for kv in consts.items()) + ";",
           "static const char* const kMoveNames[] = { " + ", ".join(json.dumps(s) for s in MOVES) + " };",
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (pid, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        if k == "choice":
            src.append('    case %d: return mpc::choiceParam("%s","%s",{%s},%d);' % (i, pid, name, ",".join(json.dumps(t) for t in c), v))
        elif k == "bool":
            src.append('    case %d: return mpc::boolParam("%s","%s",%s);' % (i, pid, name, "true" if v else "false"))
        elif k == "int":
            src.append('    case %d: return mpc::intParam("%s","%s",%d,%d,%d,"%s");' % (i, pid, name, lo, hi, v, u))
        else:
            src.append('    case %d: return mpc::%sParam("%s","%s",%.6ff,%.6ff,%.6ff,"%s",%d);' % (i, k, pid, name, lo, hi, v, u, dec))
    src += ["    default: return {};", "    }", "}", "}"]
    (root / "src/rw_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d sound and keys, %d bent, %d display), %d tabs on 6 keys"
          % (len(params), BENT0, LIVE0 - BENT0, len(params) - LIVE0, len(TABS)))


if __name__ == "__main__":
    generate()
