#!/usr/bin/env python3
"""Tile Arduboy screenshots (128x64 at any whole scale) into one picture.

Usage: montage.py OUT.png COLS SHOT.png [SHOT.png ...]
SHOT can be a frame of an animation: play.gif@12.
Lit pixels become white on black, each screen is drawn at 3x with a grey
4 px frame, like docs/img in Dust 'n Rust.
"""
import sys
from PIL import Image

SCALE, GAP, FRAME = 3, 4, (90, 90, 90)


def screen(path):
    path, _, frame = path.partition("@")
    im = Image.open(path)
    im.seek(int(frame or 0))
    im = im.convert("L")
    s = im.width // 128
    im = im.resize((128, 64), Image.NEAREST) if s > 1 else im
    im = im.point(lambda v: 255 if v > 40 else 0)
    return im.resize((128 * SCALE, 64 * SCALE), Image.NEAREST).convert("RGB")


def main():
    out, cols, paths = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
    rows = (len(paths) + cols - 1) // cols
    w, h = 128 * SCALE, 64 * SCALE
    sheet = Image.new("RGB", (cols * w + (cols + 1) * GAP, rows * h + (rows + 1) * GAP), FRAME)
    for i, p in enumerate(paths):
        r, c = divmod(i, cols)
        sheet.paste(screen(p), (GAP + c * (w + GAP), GAP + r * (h + GAP)))
    sheet.save(out, optimize=True)


if __name__ == "__main__":
    main()
