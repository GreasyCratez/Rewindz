"""demo.py - a listening tour: the test music dry, then through a dozen programs. Writes build/demo/rewindz-tour.wav."""
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

root = Path(__file__).resolve().parents[1]
names = sys.argv[1:] or ["Rented Tape", "Dusty Boom Bap", "Tape Stop Fills", "Rewind The Hook", "Half Speed Bars", "Three Head Echo", "Haunted Camcorder", "Everything Is Fine", "Bent: Shuffled Fields"]
raw = root / "build/demo/tour.f32"
subprocess.run([str(next(p for p in (root / "build").glob("probe*") if p.suffix in (".exe", ""))), "render", str(raw)] + names, check=True)
a = np.fromfile(raw, np.float32).reshape(-1, 2)
n = int(round(10.667 * 48000))
n = len(a) // round(len(a) / n)
assert len(a) == n * (len(names) + 1), "a program name is not in the bank"
parts = []
for i in range(len(names) + 1):
    p = a[i * n:(i + 1) * n].copy()
    f = 2400
    p[:240] *= np.linspace(0, 1, 240)[:, None]
    p[-f:] *= np.linspace(1, 0, f)[:, None]
    parts += [p, np.zeros((14400, 2), np.float32)]
    print("%5.1f s  %-24s peak %.2f" % (i * (n + 14400) / 48000, (["(dry)"] + names)[i], np.abs(p).max()))
x = np.concatenate(parts)
with wave.open(str(root / "build/demo/rewindz-tour.wav"), "wb") as w:
    w.setnchannels(2), w.setsampwidth(2), w.setframerate(48000)
    w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
