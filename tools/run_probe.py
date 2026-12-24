"""Builds the probe and runs its parts side by side (the CPU measurement alone, at the end).

    python tools/run_probe.py [part ...]
"""
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
want = sys.argv[1:] or ["exact", "machines", "moves", "wobble", "noise", "space", "bent", "bank", "stress", "cpu"]
subprocess.run([sys.executable, "tools/build_tool.py", "tests/probe.cpp"], cwd=root, check=True)
exe = next(p for p in (root / "build").glob("probe*") if p.suffix in (".exe", ""))


def run(part):
    r = subprocess.run([str(exe), part], cwd=root, capture_output=True, text=True, timeout=300)
    return r.returncode, r.stdout + r.stderr


bad = 0
with ThreadPoolExecutor(6) as pool:
    for code, said in pool.map(run, [w for w in want if w != "cpu"]):
        print(said.strip())
        bad |= code != 0
if "cpu" in want:
    code, said = run("cpu")
    print(said.strip())
    bad |= code != 0
print("PROBE:", "FAILED" if bad else "all parts pass")
sys.exit(bad)
