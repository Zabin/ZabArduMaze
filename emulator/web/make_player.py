#!/usr/bin/env python3
"""Bundle the Ardens web player and a game .hex into one self-contained HTML
page (no network needed to play). ArdensPlayer.js must be linked with
-sSINGLE_FILE=1 so the WebAssembly is embedded in it.

Usage: make_player.py ArdensPlayer.js game.hex out.html
"""
import json
import pathlib
import sys


def main():
    js, hexfile, out = map(pathlib.Path, sys.argv[1:4])
    template = (pathlib.Path(__file__).parent / "player.html").read_text()
    js_text = js.read_text()
    if "</script" in js_text.lower():
        sys.exit("ArdensPlayer.js contains </script>; cannot inline it safely")
    game = hexfile.read_text()
    page = (template
            .replace('"__GAME_HEX__"', json.dumps(game))
            .replace("__ARDENS_JS__", js_text))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page)
    print(f"wrote {out} ({out.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
