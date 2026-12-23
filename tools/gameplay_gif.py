#!/usr/bin/env python3
"""Record gameplay of the real .hex as an animated GIF (and still screens).

    tools/gameplay_gif.py OUT.gif SEED FIRST COUNT [--shots DIR TURN ...]

The desktop bot (test/mc --replay) and the compiled game share the same rules
and PRNG, so the bot's moves for a seed can be replayed as button presses in
the emulator. This replays run SEED (1X) from the start and records COUNT
turns from turn FIRST, both counted over the whole run. --shots also saves
the screen after the given turns, and the pause and map pages there.

Needs `make -C test mc`, `make -C emulator` and Pillow. The README's
docs/img/gameplay.gif and deeper-floor pictures are made with it.
"""
import argparse
import pathlib
import re
import subprocess
import tempfile

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
KEYS = {"up": "UP", "down": "DOWN", "left": "LEFT", "right": "RIGHT", "bomb": "A", "B": "B"}
SCALE = 3


def actions(seed):
    """(depth, button) for each turn of the bot's run."""
    out = subprocess.run([ROOT / "test/mc", "--replay", str(seed), "--diff", "1", "--bot", "player"],
                         capture_output=True, text=True, check=True).stdout
    return [(int(d), KEYS[a]) for d, a in re.findall(r"^D(\d+) T\d+ (\w+) pos", out, re.M)]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out")
    ap.add_argument("seed", type=lambda s: int(s, 0))
    ap.add_argument("first", type=int)
    ap.add_argument("count", type=int)
    ap.add_argument("--shots", nargs="+", default=[], metavar=("DIR", "TURN"))
    a = ap.parse_args()
    stills = {int(t) for t in a.shots[1:]}

    # Pick the seed on the title as emulator/tests/hunter.txt does: store it
    # as the save's last seed and press B on the SEED row. The title redraws
    # its maze when the seed changes and misses buttons meanwhile, so wait
    # after each press.
    save = [0x5A, 0x4D, 0, 0, 0, 0, 0, a.seed & 255, a.seed >> 8]
    s = [f"poke-eeprom {0x1B0 + i} {b}" for i, b in enumerate(save)] + ["reset", "frames 240"]
    for key in ("DOWN", "DOWN", "B", "UP", "UP", "A"):
        s += [f"press {key}", "frames 20"]
    depth = 0
    last = max([a.first + a.count] + [t + 1 for t in stills])
    for i, (d, key) in enumerate(actions(a.seed)[:last]):
        rec = a.first <= i < a.first + a.count
        if d != depth:   # the DEPTH screen
            depth = d
            s += ["frames 40"] + ([f"shot g{i:05d}_0"] if rec and i > a.first else []) + ["press A", "frames 10"]
        s += [f"hold {key} 3", "frames 1"] + ([f"shot g{i:05d}_1"] if rec else [])
        s += ["frames 4"] + ([f"shot g{i:05d}_2"] if rec else [])
        if i in stills:
            s += ["frames 20", f"shot t{i:05d}_play", "hold B 40", f"shot t{i:05d}_pause", "hold B+DOWN 3",
                  "hold B 5", f"shot t{i:05d}_map", "hold B+DOWN 3", "hold B 5", "frames 10"]

    with tempfile.TemporaryDirectory() as tmp:
        script = pathlib.Path(tmp, "script.txt")
        script.write_text("\n".join(s) + "\n")
        subprocess.run([ROOT / "build/ardurun", ROOT / "build/ZabArduMaze/ZabArduMaze.hex", "--script",
                        script, "--shots", tmp, "--quiet"], check=True)
        frames, ms = [], []
        for p in sorted(pathlib.Path(tmp).glob("g*.png")):
            im = Image.open(p).convert("L").resize((128, 64), Image.NEAREST).point(lambda v: 255 if v > 40 else 0)
            frames.append(im.resize((128 * SCALE, 64 * SCALE), Image.NEAREST).convert("1"))
            ms.append(900 if p.stem.endswith("_0") else 70)
        if frames:
            frames[0].save(a.out, save_all=True, append_images=frames[1:], duration=ms, loop=0, optimize=True)
        for p in pathlib.Path(tmp).glob("t*.png"):
            pathlib.Path(a.shots[0], p.name).write_bytes(p.read_bytes())


if __name__ == "__main__":
    main()
