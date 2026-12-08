#!/usr/bin/env python3
"""Convert the sim's 128x64 PGM screenshots to PNGs scaled 4x (stdlib only)."""
import pathlib, struct, sys, zlib

SCALE = 4

def convert(path):
    data = path.read_bytes()
    header, pixels = data.split(b"\n", 3)[:3], data.split(b"\n", 3)[3]
    w, h = map(int, header[1].split())
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            v = pixels[y * w + x]
            # Arduboy-ish: lit pixels pale blue-white on black.
            row += (bytes((200, 230, 255)) if v else bytes((0, 0, 0))) * SCALE
        rows += [b"\x00" + bytes(row)] * SCALE
    raw = b"".join(rows)
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w * SCALE, h * SCALE, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    path.with_suffix(".png").write_bytes(png)

for p in sorted(pathlib.Path(sys.argv[1]).glob("*.pgm")):
    convert(p)
    p.unlink()
