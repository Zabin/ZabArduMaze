# ZabArduMaze: notes for Claude

Arduboy (ATmega32u4) turn-based, seeded, procedurally generated maze
roguelike with bombs. The sketch is in `ZabArduMaze/`; it needs only the
Arduboy2 library and runs on an original (non-FX) Arduboy. User-facing docs:
`README.md`. Design: `docs/DESIGN.md`. Playtest data and recommendations:
`docs/PLAYTEST.md`.

## Hard limits (check after every game change)
- Flash 28 672 B usable (the bootloader is at 0x7000). Now about 22.9 KB.
- RAM 2 560 B. Data + bss about 2 162 B, with about 250 B of stack headroom.
  **RAM is the tight budget.** No heap, no recursion (bomb chains use a
  queue), all memory static.
- `tools/build_hex.sh ZabArduMaze` builds `build/ZabArduMaze/ZabArduMaze.hex`
  with the Arduino IDE's Leonardo flags and prints the sizes.
- Don't call `BeepPin1::freq()` with a run-time value: it takes a float and
  pulls in about 1 KB of float code. Use `hz()` in `feedback.cpp`. Don't use
  Arduino `random()`: use `fxRand()` for effects. Keep effects off the map
  PRNG (`rngNext` in `maze.cpp`), or seeded runs stop being reproducible.

## Tests (run them all before committing a game change)
- `make -C test`: desktop unit tests (generation over 3000 seeds, bomb rules,
  upgrades, bot runs with invariants). ASan and UBSan.
- `make -C test sim`: the whole sketch against `test/mock/` (a mock of
  Arduboy2). Screenshots go to `test/shots/`.
- `make -C emulator test`: the real .hex in Ardens (headless runner
  `emulator/runner/ardurun.cpp`, scripts in `emulator/tests/`). The 5
  scripts must PASS. The emulator's first seed changes with every build;
  `hunter.txt` pins seed 6A37 via `poke-eeprom` and is timed to its
  floor-1 hunter timer (retiming steps in the script's header).
- `make -C emulator web-test`: the browser player as one HTML file in
  `build/web/`, checked in headless Chromium.
- **Monte Carlo:**
  - `make -C test mc`, then `tools/mc_run.sh` (about 1 hour on 4 cores;
    `RUNS=500` for a quick version). Output: `build/mc/report.md` and
    `report.json`. `tools/mc_dashboard.py build/mc` writes the dashboard
    data files.
  - `test/mc --escape N` checks how escapable each blast shape is.
  - `test/mc --replay SEED --diff 1 --bot player` traces one run.
  - `--start-upg wide:2` starts runs with stacked upgrades.
  - `make -C test mc_fuse_N` builds a variant with `WIDE_FUSE_FREE=N`.
  - The bots never kick, and they see the whole map unless `--fog` is
    set. Compare rules with them; don't read their numbers as human
    results.

## Code map
- `maze.*`: 31×31 map of 2-bit tiles (`T_FLOOR`/`T_HARD`/`T_SOFT`; value 3
  is free since water was removed), PRNG, generation, sealed-pocket
  check (`openSealedPockets`), modifiers (Dark, Brittle, Crowded, Quiet
  from depth 3, depth 4 at 2X, on about half the floors).
- `world.*`: game state, turns, items, the hunter timer (scales with
  `floor.stairsDist`) and warning, and
  damage attribution (`damagePlayer(source)`).
- `bombs.cpp`: bombs, chains, kicks. `playerFuse()`: base 3, +1 for each
  Wide after the first (`WIDE_FUSE_FREE` in `config.h`); the reason is in
  `docs/PLAYTEST.md`.
- `enemies.cpp` (heart drops, tough enemies past the cap), `render.*`
  (two-frame animation, pause map), `feedback.*` (LED, sound, shake, banner),
  `save.*` (9 bytes of EEPROM at `EEPROM_STORAGE_SPACE_START + 0x1A0`,
  absolute 0x1B0; the suspended run, 19 bytes, at 0x1C0, written at every
  floor start and deleted on death or quit). Known and accepted for now,
  not to be documented for players: switching off mid-floor and continuing
  replays the floor from its start.
- `sprites.h` is generated: edit the ASCII art in `tools/gen_sprites.py`
  (style rules are at its top), then run `python3 tools/gen_sprites.py`.

## Working conventions
- Branch `claude/bomb-maze`, draft PR Zabin/ZabArduMaze#1. Push with
  `git -c push.negotiate=true push origin claude/bomb-maze`. Commit and push
  each finished piece, and update the PR description (REST: `gh api -X PATCH
  repos/Zabin/ZabArduMaze/pulls/1`; GraphQL is blocked).
- Prefer cutting corners over gold-plating, but it must really run on an
  Arduboy, and every cut corner goes in the README's "Known shortcuts".
- Check visual changes in emulator screenshots (`build/shots/`).
- Published artifacts: the browser emulator player and the Monte Carlo
  dashboard. Ask before republishing them.
- Runs on the user's original Arduboy (built in the Arduino IDE on
  Windows). Confirmed good on the device: sound volume, fuse and hunter
  LEDs, the pause map, floor change time. Not specifically checked: frame
  rate in the busiest scenes.
