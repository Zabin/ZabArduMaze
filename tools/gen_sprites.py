#!/usr/bin/env python3
"""Turn the ASCII art below into ZabArduMaze/sprites.h.

Each sprite is 8x8. '#' is a lit pixel. Arduboy bitmaps are stored as one
byte per column with bit 0 at the top, which is what drawBitmap() expects.

Run from the repository root:  python3 tools/gen_sprites.py

Style rules (1-bit, 8x8, no greys):
- Terrain stays quiet so actors stand out. Hard walls are a 50% dither (reads
  as grey on the OLED) with a lit top and left edge; soft blocks are crates
  with a solid frame and an X, so they read as "breakable". Terrain leaves
  the right column and bottom row black, so neighbouring blocks show seams.
- Remembered (out of sight) terrain is only a few dots, clearly dimmer.
- Actors (player, enemies, bombs) are solid shapes drawn over a black
  backing (render.cpp entity()), and each has its own silhouette: no two
  enemies share an outline, and no enemy looks like an item.
- Items are line-art icons of 7x7 or less, so they read as pick-ups.
"""
import pathlib

SPRITES = {
    "SPR_WALL": """
#######.
##.#.#..
#.#.#.#.
##.#.#..
#.#.#.#.
##.#.#..
#.#.#.#.
........""",
    "SPR_WALL_DIM": """
#.#.#.#.
........
#.......
........
#.......
........
#.......
........""",
    "SPR_SOFT": """
#######.
##...##.
#.#.#.#.
#..#..#.
#.#.#.#.
##...##.
#######.
........""",
    "SPR_SOFT_DIM": """
#.....#.
........
........
...#....
........
........
#.....#.
........""",
    "SPR_STAIRS": """
........
......##
......##
....####
....####
..######
..######
########""",
    "SPR_PLAYER": """
..###...
.#####..
.#.#.#..
.#####..
..###...
#######.
..###...
.##.##..""",
    "SPR_BOMB": """
.....#.#
....#.#.
..###...
.#####..
##.####.
#.#####.
#######.
.#####..""",
    "SPR_BOMB_SMALL": """
........
.....#..
....#...
..###...
.##.##..
.#####..
..###...
........""",
    "SPR_BLAST": """
#..#...#
.#.#..#.
..####..
######..
..######
..####..
.#..#.#.
#...#..#""",
    # Enemies, in EnemyType order starting at E_PACER.
    "SPR_PACER": """
........
........
...##...
..####..
.#.##.#.
.######.
########
.######.""",
    "SPR_WANDERER": """
........
#......#
##.##.##
###..###
#.####.#
...##...
........
........""",
    "SPR_STALKER": """
..####..
.#....#.
#..##..#
#.#..#.#
#.#..#.#
#..##..#
.#....#.
..####..""",
    "SPR_ARMORED": """
..####..
.######.
########
#......#
########
.######.
.##..##.
.##..##.""",
    "SPR_SPLITTER": """
........
.##..##.
####.###
#.#####.
#####.##
###.####
.##..##.
........""",
    "SPR_KICKER": """
........
.##..##.
#.#..#.#
.######.
########
.######.
##....##
#......#""",
    "SPR_BOMBER": """
#......#
##....##
.######.
.#.##.#.
.######.
..#..#..
.######.
.#....#.""",
    "SPR_HUNTER": """
..####..
.######.
##.##.##
#..##..#
########
########
########
#.#.#.#.""",
    # Second animation frames. Actors alternate about 4 times a second
    # (render.cpp), each enemy out of step with its neighbours.
    "SPR_PLAYER_2": """
..###...
.#####..
.#.#.#..
.#####..
#.###.#.
.#####..
..###...
.##..##.""",
    "SPR_BOMB_2": """
......#.
....##..
..###.#.
.#####..
##.####.
#.#####.
#######.
.#####..""",
    "SPR_BLAST_2": """
.#..#..#
#..##.#.
..#####.
.######.
.######.
.#####..
.#.##..#
#..#..#.""",
    "SPR_PACER_2": """
........
........
........
..####..
.######.
##.##.##
########
########""",
    "SPR_WANDERER_2": """
........
........
.##..##.
########
##.##.##
#..##..#
...##...
........""",
    "SPR_STALKER_2": """
..####..
.#....#.
#....#.#
#...#..#
#...#..#
#....#.#
.#....#.
..####..""",
    "SPR_ARMORED_2": """
..####..
.######.
########
#......#
########
.######.
.##..##.
##....##""",
    "SPR_SPLITTER_2": """
........
.###.##.
#####.##
##.####.
.####.##
####.###
.##.###.
........""",
    "SPR_KICKER_2": """
........
.##..##.
#.#..#.#
.######.
########
.######.
.##..##.
.#....#.""",
    "SPR_BOMBER_2": """
.#....#.
##....##
.######.
.#.##.#.
.######.
..####..
.######.
#......#""",
    "SPR_HUNTER_2": """
..####..
.######.
##.##.##
#..##..#
########
########
########
.#.#.#.#""",
    # Items, in Upgrade order starting at U_CAP.
    "SPR_I_CAP": """
.#......
###.#...
.#.###..
..#####.
..#####.
...###..
........
........""",
    "SPR_I_WIDE": """
...#....
...#....
...#....
###.###.
...#....
...#....
...#....
........""",
    "SPR_I_SPREAD": """
#.....#.
.#...#..
..#.#...
...#....
..#.#...
.#...#..
#.....#.
........""",
    "SPR_I_PIERCE": """
........
....#...
....##..
#######.
....##..
....#...
........
........""",
    "SPR_I_CLUSTER": """
........
.#...#..
###.###.
.#...#..
...#....
..###...
...#....
........""",
    "SPR_I_REMOTE": """
.....#..
....#...
.####...
.#..#...
.####...
.#.##...
.####...
........""",
    "SPR_I_KICK": """
.##.....
.##.....
.##.....
.##.....
.#####..
.######.
.######.
........""",
    "SPR_I_HEAL": """
.##.##..
#######.
#######.
.#####..
..###...
...#....
........
........""",
    "SPR_I_SHIELD": """
#######.
#.....#.
#.###.#.
#.###.#.
.#.#.#..
..#.#...
...#....
........""",
    "SPR_I_TORCH": """
...#....
..###...
..#.#...
...#....
..###...
...#....
...#....
...#....""",
}


def to_bytes(art):
    rows = [r for r in art.strip("\n").split("\n")]
    assert len(rows) == 8, rows
    for r in rows:
        assert len(r) == 8, r
    out = []
    for c in range(8):
        b = 0
        for r in range(8):
            if rows[r][c] == "#":
                b |= 1 << r
        out.append(b)
    return out


def main():
    lines = [
        "// Generated by tools/gen_sprites.py. Edit the ASCII art there, not this file.",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "",
    ]
    for name, art in SPRITES.items():
        data = ", ".join("0x%02X" % b for b in to_bytes(art))
        lines.append("const uint8_t %s[] PROGMEM = { %s };" % (name, data))
    lines += [
        "",
        "// Lookup tables indexed by type (index 0 unused), kept in flash. Read with pgm_read_ptr.",
        "const uint8_t* const ENEMY_SPRITES[] PROGMEM = { 0, SPR_PACER, SPR_WANDERER, SPR_STALKER,",
        "  SPR_ARMORED, SPR_SPLITTER, SPR_KICKER, SPR_BOMBER, SPR_HUNTER };",
        "const uint8_t* const ENEMY_SPRITES_2[] PROGMEM = { 0, SPR_PACER_2, SPR_WANDERER_2,",
        "  SPR_STALKER_2, SPR_ARMORED_2, SPR_SPLITTER_2, SPR_KICKER_2, SPR_BOMBER_2, SPR_HUNTER_2 };",
        "const uint8_t* const ITEM_SPRITES[] PROGMEM = { 0, SPR_I_CAP, SPR_I_WIDE, SPR_I_SPREAD,",
        "  SPR_I_PIERCE, SPR_I_CLUSTER, SPR_I_REMOTE, SPR_I_KICK, SPR_I_HEAL, SPR_I_SHIELD,",
        "  SPR_I_TORCH };",
        "",
    ]
    root = pathlib.Path(__file__).resolve().parent.parent
    (root / "ZabArduMaze" / "sprites.h").write_text("\n".join(lines))


if __name__ == "__main__":
    main()
