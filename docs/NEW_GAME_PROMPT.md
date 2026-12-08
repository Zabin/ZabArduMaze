I want to make a new Arduboy game in this repository: a real-time action-adventure dungeon crawler. Think top-down sword fighting and dungeon items in the style of the classic 16-bit action-adventure games, but entirely original: our own name, characters, story and art. Don't use names, characters, art or music from any existing game. The maps are procedurally generated, dungeon-style.

It must run on an original Arduboy (ATmega32u4, non-FX): 28 672 bytes of flash below the bootloader, 2 560 bytes of RAM, and only the Arduboy2 library. I'll build it in the Arduino IDE on Windows and play it on my own Arduboy.

## Start from my previous Arduboy game

My earlier game, ZabArduMaze (GitHub: Zabin/ZabArduMaze), is a turn-based bomb-maze roguelike that runs on my Arduboy. A lot of its tooling and engine code should be copied here rather than rewritten. Attach that repository read-only and clone it next to this one. Take the code from `main` if `main` contains `ZabArduMaze/ZabArduMaze.ino`; otherwise use the branch `claude/bomb-maze`. Read its `CLAUDE.md` and `README.md` first: they explain the limits, the tests and the conventions.

Copy, don't share as a library. The Arduino IDE wants every sketch file in the sketch's own folder. Don't change the ZabArduMaze repository.

**Copy as is (then rename paths and the sketch name):**
- `tools/build_hex.sh`, `tools/data_end.sh`, `tools/pgm_to_png.py`: build the .hex with the Arduino IDE's flags and print flash and RAM; find the end of data for stack checks.
- `emulator/`, everything in it: Ardens fetch script, the headless runner `runner/ardurun.cpp` (script commands: press, hold, frames, shot, expect-led, expect-sound, expect-eeprom, poke-eeprom, expect-stack-free, reset, ...) and the browser player build (`web/`). Replace the game-specific test scripts with new ones; keep `helloworld.txt` and `buttons.txt`.
- `test/mock/` (a desktop stand-in for Arduboy2, EEPROM and pgmspace) and the `test/Makefile` pattern: host unit tests with ASan/UBSan plus a sim that runs the whole sketch against the mock and saves screenshots.
- `tools/gen_sprites.py` and `tools/gen_logo.py`: ASCII art to PROGMEM headers. Keep the generators and the style rules; replace the art.

**Copy and adapt:**
- `ZabArduMaze/feedback.*`: LED, screen shake, flash frame, banner, pickup toast, effects PRNG (`fxRand`), and the PROGMEM tune player (`playTune`). Keep the rule that sound pitch is computed with the integer `hz()`. `BeepPin1::freq()` with a run-time value pulls in about 1 KB of float code.
- `ZabArduMaze/save.*`: EEPROM save (best results, run count, last seed) and the suspend save written at each floor start, deleted on death or quit. Use a different EEPROM address from ZabArduMaze (it uses 0x1B0-0x1D2) so both games' saves survive on one Arduboy.
- `ZabArduMaze/maze.*`: keep the map PRNG (`rngNext`/`rngRange`, separate from the effects PRNG so seeded runs replay exactly), `floorSeed()`, 2-bit tile packing and the BFS helpers. Replace the generator.
- `ZabArduMaze/render.*`: sprite/entity drawing helpers, HUD pattern, two-frame animation, pause screen and pause map. The pause map becomes the dungeon map.
- `ZabArduMaze/ZabArduMaze.ino`: the state machine (title, intro, play, pause, dead), held-direction repeat, title menu with seed entry, and the `titleWait` fix. In Arduboy2, `pressed()` reads the pins live but `justPressed()` uses the state polled at frame start, so the title must ignore buttons until all are released.
- `bombs.cpp`: blasts, chains and breakable blocks. This can become a bomb item that opens cracked walls.
- `CLAUDE.md` conventions: hard limits section, tests to run before every commit, code map, "Known shortcuts" in the README for every cut corner.

**Don't copy:** the turn loop (`world.cpp`), the enemy AI code, the Monte Carlo bots and the art. This game is real-time.

## Design to start from

- **Run structure:** a roguelike chain of procedurally generated dungeons. Each "floor" is a whole dungeon ending in a boss. Permadeath, with the suspend save so the player can switch off between dungeons. Seeds can be entered and shared, as in ZabArduMaze.
- **Dungeons:** a grid of rooms, each room one screen (16×7 tiles of 8 px, plus a HUD row), with a scroll or flip between rooms. Store only the room graph (about 64 bytes for an 8×8 grid). Regenerate each room's tiles from the seed when the player enters it, which keeps RAM low.
  - A spanning tree of rooms, plus a few loops.
  - Small keys open locked doors; each key is always reachable before its door.
  - One dungeon item per dungeon opens the way on (e.g. bombs for cracked walls).
  - A big key opens the boss room.
  - Room templates: open hall, pillars, pits, enemy arena, item room.
- **Combat:**
  - Smooth movement in fixed point; never use floats.
  - A sword swing with a short arc hitbox, plus a charged spin attack.
  - A shield that blocks from the front.
  - Knockback on both sides and invulnerability frames.
  - Enemies telegraph their attacks.
- **Upgrades:**
  - heart containers from bosses;
  - sword and shield levels;
  - dungeon items that carry over within a run;
  - a currency (give it an original name) spent at a shop between dungeons.
- **Rough budget:**
  - Flash: carried-over engine pieces about 8-10 KB; physics, combat and generator about 8-10 KB; the rest (about 8 KB) for enemies, items, bosses and art.
  - RAM: about 8 enemies at about 10 bytes and 6 projectiles. All memory static, no heap, no recursion.

## Phases

Do phase 1 in this chat, then stop and report.

1. **Setup:**
   - Copy the starter kit.
   - Get a blank sketch (title screen with the game's name, a placeholder logo, one tune) through:
     - the .hex build with sizes printed;
     - the desktop sim with a screenshot;
     - a new emulator script that boots, shows the title and checks the tune plays;
     - the browser player build and its headless Chromium check.
   - Write `CLAUDE.md` and a README with install steps for an original Arduboy. Include "download the whole sketch folder, not just the .ino", because the Arduino IDE needs every file.
2. **Vertical slice:** one hand-made room, smooth movement, sword, one enemy, hearts and knockback, so I can check how it feels on my Arduboy early.
3. **Dungeon generator:** the room graph with keys and locks, and room templates. Add desktop tests that check solvability and determinism over thousands of seeds.
4. **Enemies:** 4-6 types with telegraphs.
5. **Items and progression:** bombs (from ZabArduMaze), one or two more items, the shop, upgrades.
6. **Bosses:** one per dungeon.
7. **Polish and playtest numbers:** title and logo, tunes, map, save. A Monte Carlo of the generator, plus whatever combat stats are practical.

## How to work with me

- Cut corners rather than gold-plate, but it must really run on an Arduboy, and every cut corner goes in the README's "Known shortcuts".
- Check flash and RAM after every game change; RAM is the tight budget.
- Check visual changes in emulator screenshots.
- Commit and push each finished piece to a branch, and keep a draft PR up to date.
- Ask me before publishing or republishing anything outside the repository (for example a browser player page).
- Before phase 1, ask me only what you can't decide yourself. The game's name is one such question; suggest a few original names.
