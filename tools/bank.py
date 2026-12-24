"""The programs. Writes src/rw_bank.h. Levels come from tools/levels.json (written by tools/level_bank.py), so a program can
be edited here and levelled again without touching its other settings.

    python tools/bank.py
"""
import json
import pathlib

from panel import ID, params

root = pathlib.Path(__file__).resolve().parents[1]
BANK = []


def P(name, machine="VHS SP", steps=None, **kw):
    kw = dict(machine=machine, **kw)
    if steps:                       # "p..s" : one letter a step
        kw.update(timer="On", steps=len(steps))
        letters = {".": "Play", "s": "Stop", "p": "Pause", "w": "Rewind", "f": "Forward", "l": "Slow", "r": "Reverse"}
        for i, c in enumerate(steps):
            kw["step%02d" % (i + 1)] = letters[c]
    BANK.append((name, kw))


# ---- the machines, ready to use -------------------------------------------------------------------------------------------
P("Rented Tape", wow=30, flutter=25, drops=15, hiss=26)
P("Studio Glue", "Studio Reel", drive=9, wow=10, flutter=8, drops=0, hiss=12, spread=10, scrape=5, mech=0)
P("Warm Reel", "Home Reel", drive=10, wow=22, flutter=15, drops=4, hiss=20, bump=130, bias=15)
P("Mixtape Side A", "Chrome Deck", drive=8, wow=20, flutter=22, drops=8, hiss=24, stock="Chrome")
P("Bedroom Four Track", "Four Track", drive=13, wow=28, flutter=26, drops=10, hiss=30, nr=22, spread=30)
P("Hot Metal Tape", "Chrome Deck", drive=19, stock="Metal", wow=12, flutter=12, drops=2, hiss=16, bump=120)
P("Corner Boombox", "Boombox", drive=11, wow=30, flutter=30, hiss=26, drops=14)
P("Bus Ride Player", "Pocket Player", drive=8, wow=36, flutter=44, hiss=28, drops=18, spread=35, scrape=25)
P("Truck Stop Eight Track", "Eight Track", drive=11, wow=38, flutter=30, ghost=26, hiss=28, drops=14, azimuth=25)
P("Clean Hi-Fi Deck", "VHS Hi-Fi", drive=7, wow=20, flutter=16, drops=6, hiss=30, buzz=14, mech=0)

# ---- lo-fi, chill and boom bap ----------------------------------------------------------------------------------------------
P("Study Session", "VHS LP", wow=42, flutter=20, drops=16, hiss=30, drive=9, crackle=22, tone=-12, width=85)
P("Dusty Boom Bap", "Ferric Deck", drive=17, bias=-18, wow=20, flutter=22, hiss=28, crackle=28, bump=150, stereo="Machine")
P("Rainy Window", "VHS EP", wow=48, flutter=18, drops=18, hiss=32, snow=14, room=22, rsize=50, rtone=30, tone=-10)
P("Sleepy Piano", "Home Reel", wow=52, wowrate=0.5, flutter=20, spread=45, drops=14, hiss=24, tone=-20, room=16, rsize=40)
P("Slow Sunday", "Ferric Deck", vari=-2.0, wow=40, flutter=20, drops=12, hiss=26, tone=-14, bump=140)
P("Third Copy", "VHS SP", copies=4, wow=30, flutter=24, drops=20, hiss=24, drive=8)
P("Beat Tape Dub", "Four Track", copies=3, drive=15, wow=26, flutter=20, hiss=20, bump=140, drops=10, agc=20)
P("Coffee Shop Radio", "Boombox", speaker="Next Room", drive=10, room=26, rsize=38, wow=26, hiss=18, mix=100)

# ---- synthwave, vaporwave, nostalgia ------------------------------------------------------------------------------------------
P("Mall Fountain", "VHS EP", vari=-3.0, wow=40, wowrate=0.45, flutter=16, room=46, rsize=78, rtone=48, rwobble=70, hiss=20, drops=12)
P("Neon Credits", "VHS Hi-Fi", drive=9, wow=30, flutter=14, double=52, lag=14, sweep=35, room=28, rsize=66, hiss=22, spread=40)
P("Saturday Cartoon", "VHS SP", speaker="TV Set", drive=10, wow=34, flutter=26, hiss=28, drops=16, tracking=8)
P("Workout Tape", "VHS SP", drive=14, wow=26, flutter=34, double=30, lag=8, tracking=10, hiss=26, agc=30)
P("Training Video 1987", "VHS LP", wow=50, wowrate=0.9, flutter=26, hum=16, hiss=34, drops=20, agc=35, speaker="TV Set")
P("Wedding Video", "Camcorder", wow=34, flutter=24, hiss=28, drops=14, room=20, rsize=46, agc=30)
P("Chrome Sunset", "Chrome Deck", drive=10, double=70, lag=5, sweep=55, sweeprate=0.18, wow=24, flutter=12, hiss=14, drops=4)
P("Lost Broadcast", "VHS EP", wow=44, flutter=28, snow=34, tracking=28, hiss=30, ghost=40, drops=26, drive=11)

# ---- wobble and melt -----------------------------------------------------------------------------------------------------------
P("Seasick", "Home Reel", wow=78, wowrate=0.62, flutter=14, spread=50, drops=6, hiss=16)
P("Left In The Sun", "Ferric Deck", stock="Baked", melt=62, wow=40, flutter=26, drops=26, hiss=24, scrape=30)
P("Melted Cassette", "Pocket Player", melt=88, wow=46, flutter=30, spread=60, drops=20, hiss=20, chew=16)
P("Flat Batteries", "Pocket Player", sag=78, sagtime=260, wow=46, flutter=34, vari=-1.0, drive=12, hiss=24, drops=12)
P("Nervous Flutter", "Projector", flutter=74, flutrate=9.5, wow=16, hiss=18, drops=8, mech=30)
P("Wide Drift", "Studio Reel", wow=34, wowrate=0.35, flutter=14, spread=100, drops=0, hiss=10, double=26, lag=18, sweep=20)
P("Warped Choir", "VHS Hi-Fi", wow=58, wowrate=1.4, flutter=20, double=80, lag=19, sweep=60, sweeprate=0.5, hiss=14, drops=4)
P("Vibrato Reel", "Home Reel", wow=64, wowrate=4.6, flutter=10, hiss=12, drops=0, spread=20)

# ---- damage ----------------------------------------------------------------------------------------------------------------------
P("Chewed Up", "Ferric Deck", chew=66, drops=40, dropdepth=78, wow=30, flutter=26, hiss=26, drive=9)
P("Swiss Cheese", "VHS SP", drops=76, droplen=26, dropdepth=92, wow=24, flutter=20, hiss=20)
P("Bad Tracking", "VHS LP", tracking=58, buzz=30, snow=16, wow=34, flutter=24, hiss=28, tear=16)
P("Head Clog", "VHS EP", tracking=36, azimuth=60, drops=46, droplen=60, snow=30, wow=30, hiss=34, tone=-16)
P("Torn Picture", "VHS SP", tear=56, tracking=30, buzz=36, wow=20, flutter=24, hiss=24)
P("Magnet On The Reel", "Ferric Deck", magnet=84, magrate="1/4", drive=10, wow=22, flutter=16, hiss=18)
P("Eighth Copy", "VHS EP", copies=8, wow=30, flutter=26, drops=28, hiss=16, drive=6, tracking=12)
P("Found In A Flood", "VHS EP", wear=180, stock="Baked", drops=52, chew=30, melt=30, wow=46, flutter=30, hiss=26, hum=20)
P("Evidence Tape", "Micro Recorder", drive=12, wow=36, flutter=34, hiss=28, drops=22, mech=34, agc=40)

# ---- crushed and small ------------------------------------------------------------------------------------------------------------
P("Toy Camera", "Toy Camera", drive=10, wow=34, flutter=30, hiss=20, drops=16)
P("Digital Eight", "8 mm PCM", pcm=34, drive=10, wow=8, flutter=6, drops=10, hiss=24, bump=80)
P("Answering Machine", "Answer Phone", drive=12, wow=30, flutter=24, hiss=24, crackle=16, speaker="Telephone")
P("Viewfinder", "Camcorder", speaker="Viewfinder", drive=9, wow=20, flutter=18, hiss=20)
P("Baby Phone", "Micro Recorder", speaker="Baby Phone", drive=8, hiss=18, snow=16, wow=16)
P("Red Needles", "Four Track", drive=30, bias=-55, wow=12, flutter=12, hiss=10, drops=4, tone=-14, bump=130)
P("Drum Bus Crush", "Ferric Deck", drive=22, agc=55, bias=-20, wow=8, flutter=8, hiss=8, drops=2, bump=150, mix=78, mech=0)
P("School Projector", "Projector", drive=9, wow=36, flutter=36, crackle=30, hum=18, mech=46, hiss=22, drops=22)

# ---- moves: the transport in time with the song --------------------------------------------------------------------------------------
P("Tape Stop Fills", "Chrome Deck", steps="...............s", steplen="1/8", stoptime=420, starttime=60, back="Next Beat", wow=16, flutter=14, hiss=14, drops=4)
P("Rewind The Hook", "VHS SP", steps="......w.......ww", steplen="1/4", shuttle=4.0, back="Next Beat", wow=24, hiss=22)
P("Half Speed Bars", "Ferric Deck", steps="...l", steplen="1/2", slowspeed="1/2", cycle="1/2", back="Next Beat", wow=20, hiss=16, drive=10)
P("Pause Button Edit", "Boombox", steps="....p.....p...pp", steplen="1/16", pausesize="1/16", back="Cut", drive=12, wow=14, flutter=14, hiss=14)
P("Field Stutter", "VHS SP", steps="...p...p...p.pp.", steplen="1/16", pausesize="Field", back="Cut", wow=14, flutter=10, hiss=16, tracking=10)
P("Backwards Beat", "Four Track", steps="...r..r....r..rr", steplen="1/8", cycle="1/8", back="Cut", drive=11, wow=16, hiss=14)
P("Nobody Is Driving", "VHS LP", auto=58, autoevery="1/4", autolen="1/8", autoset="Everything", pausesize="1/16", stoptime=300, starttime=120, back="Next Beat", wow=26, hiss=22)
P("Gentle Ghost Hands", "Home Reel", auto=36, autoevery="1/2", autolen="1/4", autoset="Gentle", cycle="1/2", back="Next Beat", wow=30, flutter=14, hiss=16, room=24, rsize=60)
P("Shuttle Search", "VHS SP", auto=44, autoevery="1/2", autolen="1/4", autoset="Winding", shuttle=5.5, back="Next Beat", wow=18, hiss=22, tracking=8)

# ---- layers, echo, space ---------------------------------------------------------------------------------------------------------------
P("Sound On Sound", "Home Reel", layers=78, layerlen="2 Bars", drive=8, wow=26, flutter=12, hiss=10, drops=6)
P("Endless Loop Cart", "Eight Track", layers=62, layerlen="1 Bar", ghost=24, wow=26, flutter=20, hiss=14, drops=10)
P("Three Head Echo", "Home Reel", echo=52, echotime="1/4 D", echofb=46, heads="Three", wow=24, flutter=16, hiss=12, drive=9, drops=2)
P("Dub Plate Delay", "Ferric Deck", echo=62, echotime="1/8 D", echofb=66, heads="Side To Side", drive=13, wow=28, hiss=12, lowcut=8, drops=4)
P("Slap In The Garage", "Four Track", echo=42, echotime="1/16", echofb=12, room=20, rsize=26, rtone=60, drive=14, wow=14, hiss=12, drops=2)
P("Other Side Bleed", "Ferric Deck", sideb=66, ghost=34, wow=34, flutter=18, hiss=20, drops=12, room=20, rsize=60)
P("Haunted Camcorder", "Camcorder", sideb=46, ghost=52, room=48, rsize=82, rtone=28, rwobble=80, wow=50, flutter=24, tracking=18, hiss=24, melt=26)
P("Tape Flanger", "Studio Reel", double=100, lag=0.4, sweep=70, sweeprate=0.12, wow=8, flutter=6, hiss=6, drops=0, drive=8, spread=0)
P("Double Tracked", "Studio Reel", double=74, lag=24, sweep=16, wow=20, flutter=14, spread=40, hiss=6, drops=0, drive=7)
P("Cathedral On VHS", "VHS LP", room=72, rsize=100, rtone=40, rwobble=75, wow=38, flutter=16, hiss=16, drops=10, lowcut=14)
P("Everything Is Fine", "VHS EP", wear=150, wow=62, flutter=44, melt=34, drops=48, chew=36, tracking=40, snow=20, buzz=20, copies=3, auto=30, autoevery="1/2", autolen="1/8", pausesize="1/32", back="Next Beat", hiss=24)

# ---- BENT ------------------------------------------------------------------------------------------------------------------------------------
P("Bent: Hunting Servo", "VHS SP", b_bend=1, b_servo=68, wow=16, flutter=14, hiss=16)
P("Bent: One Head Dead", "VHS SP", b_bend=1, b_head=88, b_leak=20, wow=20, flutter=16, hiss=18)
P("Bent: Shuffled Fields", "VHS LP", b_bend=1, b_shuffle=62, b_field="Long", wow=18, flutter=12, hiss=16)
P("Bent: Metal Capstan", "Chrome Deck", b_bend=1, b_comb=56, b_field="Stock", wow=26, flutter=16, hiss=10)
P("Bent: Over The Carrier", "VHS Hi-Fi", b_bend=1, b_over=58, b_leak=30, wow=20, flutter=12, hiss=12)
P("Bent: Sync Lost", "VHS EP", b_bend=1, b_servo=46, b_head=50, b_shuffle=30, b_leak=52, b_field="Short", tracking=26, wow=24, hiss=18)


def values():
    f = root / "tools/levels.json"
    level = json.loads(f.read_text()) if f.exists() else {}
    out = []
    for name, kw in BANK:
        kw = dict(kw)
        if name in level:
            kw["output"] = round(level[name], 1)
        row = []
        for pid, x in kw.items():
            _, pname, dflt, lo, hi, _, kind, opts, _ = params[ID[pid]]
            if kind == "choice":
                x = opts.index(x) if isinstance(x, str) else x
            assert lo <= x <= hi, (name, pid, x)
            if abs(x - dflt) > 1e-6:
                row.append((ID[pid], pid, float(x)))
        out.append((name, sorted(row)))
    assert len({n for n, _ in out}) == len(out), "two programs with one name"
    assert all(len(n) <= 24 for n, _ in out), [n for n, _ in out if len(n) > 24]
    return out


def generate():
    v = values()
    s = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "rw_params.h"', "#include <vector>", "namespace rw {",
         "struct Setting { int p; float v; };", "struct Program { const char* name; std::vector<Setting> set; };",
         "inline const std::vector<Program>& bank()", "{", "    static const std::vector<Program> b = {"]
    for name, row in v:
        s.append('        { "%s", { %s } },' % (name, ", ".join("{ k%s, %sf }" % (pid, repr(x)) for _, pid, x in row)))
    s += ["    };", "    return b;", "}", "}"]
    (root / "src/rw_bank.h").write_text("\n".join(s) + "\n", encoding="utf-8")
    print("bank: %d programs" % len(v))


if __name__ == "__main__":
    generate()
