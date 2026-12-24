"""Pictures of the sound: python tools/look.py "Program" ... -> build/look.png (spectrogram and level, the dry music first)."""
import pathlib, subprocess, sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
root = pathlib.Path(__file__).resolve().parents[1]
names = sys.argv[1:]
raw = root / "build/look.f32"
subprocess.run([str(root / "build/probe.exe"), "render", str(raw)] + names, check=True)
a = np.fromfile(raw, dtype=np.float32).reshape(1 + len(names), -1, 2)
cols = 3; rows = -(-len(a) // cols)
fig, ax = plt.subplots(rows * 2, cols, figsize=(21, 3.4 * rows), gridspec_kw=dict(height_ratios=[3, 1] * rows), squeeze=False)
for i, x in enumerate(a):
    s, w = ax[2 * (i // cols)][i % cols], ax[2 * (i // cols) + 1][i % cols]
    s.specgram(x[:, 0] + 1e-9, NFFT=2048, Fs=48000, noverlap=1536, vmin=-150, vmax=-40, cmap="magma"); s.set_yscale("symlog", linthresh=500); s.set_ylim(30, 20000)
    s.set_title((["dry"] + names)[i], fontsize=11); w.plot(x[::16, 0], lw=.4); w.plot(x[::16, 1] - 0, lw=.3); w.set_ylim(-1, 1); w.set_xlim(0, len(x) / 16)
    for q in (s, w): q.set_xticks([])
plt.tight_layout(); plt.savefig(root / "build/look.png", dpi=62)
