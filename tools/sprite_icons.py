#!/usr/bin/env python3
"""Write docs/img/icons/*.png, the README's enemy and upgrade pictures, from
the ASCII art in gen_sprites.py (4x, white on black, one pixel of margin)."""
import pathlib

from PIL import Image

from gen_sprites import SPRITES, to_bytes

OUT = pathlib.Path(__file__).resolve().parent.parent / "docs" / "img" / "icons"
ENEMIES = "PACER WANDERER STALKER ARMORED SPLITTER KICKER BOMBER HUNTER".split()


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, art in SPRITES.items():
        name = name[len("SPR_"):]
        if name not in ENEMIES and not name.startswith("I_"):
            continue
        im = Image.new("1", (10, 10))
        for x, column in enumerate(to_bytes(art)):
            for y in range(8):
                im.putpixel((x + 1, y + 1), column >> y & 1)
        im.resize((40, 40), Image.NEAREST).save(OUT / (name.removeprefix("I_").lower() + ".png"), optimize=True)


if __name__ == "__main__":
    main()
