#!/usr/bin/env bash
# Remake the README's pictures in docs/img/ from the real .hex: gameplay.gif,
# screens.png and icons/. Run it after a change to the screens or sprites.
# Needs Pillow. The gameplay is a bot run (tools/gameplay_gif.py), so after
# a change to the rules pick a new seed and turns there.
set -euo pipefail
cd "$(dirname "$0")/.."
make -C test mc > /dev/null
make -C emulator test > /dev/null      # also builds the .hex; screens in build/shots
S=build/shots

python3 tools/sprite_icons.py
# Seed 6E50: floor 10 (Brittle), four kills, two hearts and the stairs.
python3 tools/gameplay_gif.py docs/img/gameplay.gif 0x6E50 1046 62 --shots $S 1100
cp $S/t01100_map.png $S/readme_map.png
cp $S/t01100_pause.png $S/readme_pause.png
# Seed 3D6F: Wide picked up on floor 1, and the way into a Crowded floor 6.
python3 tools/gameplay_gif.py $S/readme.gif 0x3D6F 0 1 --shots $S 20 799
python3 tools/montage.py docs/img/screens.png 3 \
  $S/zm_title.png $S/t00799_play.png $S/t00020_play.png \
  docs/img/gameplay.gif@39 $S/hunter_banner.png $S/readme_pause.png \
  $S/readme_map.png $S/zm_continue.png $S/zm_dead.png
echo "wrote docs/img/gameplay.gif, screens.png and icons/"
