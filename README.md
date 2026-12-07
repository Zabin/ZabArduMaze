# ZabArduMaze
Arduboy bomb-maze roguelike.

A turn-based, seeded, procedurally generated maze roguelike with Bomberman-style
bombs. Go as deep as you can. Each floor is a new maze generated from the run
seed, so the same seed always gives the same floors.

## Play
| Button | Action |
|---|---|
| D-pad | Move one tile (hold to repeat). Walking into a bomb kicks it if you have Kick |
| A | Drop a bomb |
| B (tap) | Wait a turn, or detonate with Remote |
| B (hold) | Pause: seed, floor and upgrades. Press A while holding B to quit the run |

Enemies, fuses and timers only move when you act. The RGB LED blinks and the
speaker ticks while a bomb is burning, faster as it gets close.

**Modes:** FREE (no enemies), 1X (normal), 2X (hard: more enemies, sooner, faster).
On the title screen, A on the SEED row picks a new random seed, B restores the
last seed, and left/right step through seeds so you can share one.

**Upgrades** (all equally likely, picked by the floor seed; a second copy of a
flag upgrade gives a bonus):
Bombs +1, Wide (range), Spread (diagonals), Pierce (through blocks; level 2 also
through one wall), Cluster (extra small bombs), Remote (level 2: one bomb at a
time), Kick (level 2: slides further and over enemies), Heal, Shield, Torch.

**Floor modifiers** from depth 3: Dark, Brittle, Crowded, Flooded (no bombs in
water), Quiet (few enemies, the hunter comes sooner).

**The hunter:** stay too long on a floor (240 turns at 1X, 120 at 2X, half that
on Quiet floors; never in FREE) and a flickering wraith comes for you through
the walls. It has 3 HP and moves every 3rd turn (every 2nd at 2X). 30 turns
before it arrives, the LED pulses purple, a low tone sounds and a `!` blinks
at the right of the HUD. When it arrives, the LED glows purple, a falling
three-note moan plays and "SOMETHING STIRS" flashes on screen. It comes in at
the entrance, or up the stairs if you are standing on the entrance.

## Build
The sketch is in `ZabArduMaze/` and needs only the
[Arduboy2](https://github.com/MLXXXp/Arduboy2) library.

- **Arduino IDE:** install the Arduboy board package and the Arduboy2 library,
  open `ZabArduMaze/ZabArduMaze.ino`, select the Arduboy board and upload.
- **arduino-cli:**
```bash
arduino-cli compile --fqbn arduboy:avr:arduboy ZabArduMaze
```

## Tests
The game logic is plain C++, so it builds and runs on a desktop:
```bash
make -C test
```
checks maze generation over 3000 seeds (determinism, solid border,
reachability of every cell and the stairs), the bomb rules and upgrades, and
plays 300 bot runs checking invariants every turn.

```bash
make -C test sim
```
runs the whole sketch against a mock of the Arduboy2 library with scripted
button presses and writes screenshots to `test/shots/` (the mock uses its own
small font, not the real Arduboy one).

### Monte Carlo playtesting
```bash
tools/mc_run.sh
```
plays tens of thousands of seeded runs with scripted bots (`test/montecarlo.cpp`)
and writes `build/mc/report.md`: depth reached per mode, death causes, hunter
pressure, the value of each upgrade, floor modifiers, floor generation at
scale (100 000 floors per depth) and the worst seeds. It takes about 15
minutes on 4 cores; `RUNS=500 tools/mc_run.sh` is a quick version.

The bots play fair (no free upgrades, the same actions as a player, a turn cap
per floor so a stuck bot is counted):
- **wanderer**: random moves and bombs, a floor for comparison.
- **runner**: shortest way to the stairs, bombs soft blocks in the way, keeps
  out of blast lines using a danger map built from fuses and ranges.
- **player**: the runner, plus it picks up nearby items, bombs enemies in
  line, avoids enemies and dead ends near them, and leaves before the hunter.

By default bots see the whole map, so results are optimistic; `--fog` limits
them to what the player has seen. To dig into one run:
```bash
test/mc --replay SEED --diff 1 --bot player
```
prints every turn and the map where the run ended. Bots aren't people: treat
the player bot as a reference point for comparing changes, not as how
players will do. `tools/mc_dashboard.py` turns the report into the data files
of the results dashboard.

First full batch (5 000 runs per bot and mode):
- **Water softlock (bug):** about 3.8% of floors from depth 3 can't be
  finished with basic bombs. A soft block on the only way to the stairs can
  only be reached from a water tile, and bombs fizzle in water. These are
  Flooded floors, which also have the highest death rate (34% per floor at
  1X against 9% for normal floors).
- **Depth:** the player bot reaches median depth 6 at 1X and 3 at 2X (p90 11
  and 5). With fog of war it reaches about half that.
- **Deaths:** pacers cause most deaths on floors 1-2; stalkers take over from
  depth 3. Own bombs cause 12% of deaths at 1X, and the hunter 10%.
- **Hunter at 2X:** it appears on 47% of the player bot's floors, because its
  120-turn timer is close to the median floor time (112 turns).
- **Upgrades:** Spread, Shield, Remote and Heal are worth +0.6 to +0.9 depth
  as a starting upgrade. Bombs, Pierce, Kick and Torch measure as flat, partly
  because of the bot (it never kicks and sees the whole map).

## Emulator
The real compiled `.hex` runs on [Ardens](https://github.com/tiberiusbrown/Ardens)
(an ATmega32u4 Arduboy emulator by Peter Brown, MIT licence, pinned at commit
`5653e15`). Needs `gcc-avr`, `avr-libc`, `cmake` and a C++17 compiler; the AVR
core, Arduboy2 and Ardens are fetched into `build/deps/` on first use.

```bash
tools/build_hex.sh ZabArduMaze
```
builds `build/ZabArduMaze/ZabArduMaze.hex` the way the Arduino IDE does for a
Leonardo/Arduboy and prints its size.

```bash
make -C emulator test
```
runs the headless runner (`emulator/runner/ardurun.cpp`) on scripts in
`emulator/tests/`: the Arduboy2 HelloWorld and Buttons examples (sanity
checks of the emulator), a ZabArduMaze walkthrough (title, intro, bomb with
red LED and fuse tick, pause, death, EEPROM survives a reset) and a soak of
about 15 000 frames of random play over 20 runs. Screenshots go to
`build/shots/`. Script commands are listed at the top of `ardurun.cpp`
(`press`, `hold`, `frames`, `shot`, `expect-led`, `expect-sound`,
`expect-eeprom`, `expect-stack-free`, `reset`, ...).

```bash
make -C emulator web-test
```
builds the browser player (Ardens compiled with Emscripten, fetched into
`build/deps/emsdk`) into one HTML file, `build/web/zabardumaze-emulator.html`,
and checks it in headless Chromium. Open the file to play; drop any other
Arduboy `.hex` on the screen to run it instead.

### Measured on the AVR build
- Flash 21 062 B of 28 672 B (the last 4 KB is the bootloader); the image ends
  at 0x5246.
- RAM 2 145 B of 2 560 B for data and bss. Lowest stack seen: 302 B above the
  data. All memory is static: no heap, no recursion (bomb chains use a queue),
  so deeper floors don't use more stack.
- The Arduboy2 boot logo takes about 3 s, during which buttons are ignored.

### Known shortcuts
Things that were cut or not verified:
- **Not yet tried on a physical Arduboy.** Ardens emulates the 32u4, display,
  LED and EEPROM closely, but real-device timing, sound volume and LED
  brightness are unchecked.
- The stack margin comes from the emulated play paths, not from a worst-case
  static analysis.
- The emulator soak never reaches floor 2 (random play doesn't find the
  stairs), so deeper floors are covered only by the desktop tests
  (`make -C test`).
- Sound tests only check that a tone played, not its pitch.
- Under emulation the seed is always `D4C3`, because the ADC noise used for
  seeding is deterministic there. Real hardware varies.
- In the published browser page, F2 (screenshot) does nothing, because
  downloads are blocked there. It works when the HTML file is opened locally.
- The web build uses emsdk 7.0.3 and ignores a binaryen version warning.

## Layout
| Path | What |
|---|---|
| `ZabArduMaze/maze.*` | Map storage, PRNG, floor generation |
| `ZabArduMaze/world.*` | Game state, player, turns, items |
| `ZabArduMaze/bombs.cpp` | Bombs, explosions, chains, kicking |
| `ZabArduMaze/enemies.cpp` | Enemy AI and spawning |
| `ZabArduMaze/render.*` | Drawing and HUD |
| `ZabArduMaze/feedback.*` | LED, sound, flash and shake |
| `ZabArduMaze/save.*` | EEPROM best depth, runs, last seed |
| `ZabArduMaze/sprites.h` | Generated by `tools/gen_sprites.py` from ASCII art |
| `docs/DESIGN.md` | Design notes |
