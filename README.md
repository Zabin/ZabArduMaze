# ZabArduMaze
Arduboy bomb-maze roguelike.

A turn-based, seeded, procedurally generated maze roguelike with Bomberman-style
bombs. Go as deep as you can. Each floor is a new maze generated from the run
seed, so the same seed always gives the same floors.

![Title, the first floor, a blast, an upgrade picked up, the pause screen and death](docs/img/screens.png)

(Screens from the desktop test build, `make -C test sim`, whose font is a
little different from the Arduboy's.)

## Playtest results
Bots play thousands of seeded runs through the real game code. The
[playtest dashboard](docs/playtest/README.md) has the charts and numbers:
how deep each bot gets in each mode, what kills you at each depth, the
hunter, what each upgrade is worth and floor generation at scale; the full
tables are in [docs/playtest/report.md](docs/playtest/report.md) and the
findings and the changes made because of them in
[docs/PLAYTEST.md](docs/PLAYTEST.md). On the current build the player bot
reaches median depth 7 at 1X and 4 at 2X.

![Share of runs still going at each depth](docs/playtest/survival.png)

## Play
| Button | Action |
|---|---|
| D-pad | Move one tile (hold to repeat). Walking into a bomb kicks it if you have Kick |
| A | Drop a bomb |
| B (tap) | Wait a turn, or detonate with Remote |
| B (hold) | Pause: seed, floor and upgrades. While holding B, DOWN switches to the floor map (what you have seen, the stairs once found) and A quits the run |

Enemies, fuses and timers only move when you act. The RGB LED blinks and the
speaker ticks while a bomb is burning, faster as it gets close.

**Modes:** FREE (no enemies), 1X (normal), 2X (hard: more enemies, sooner, faster).

**Title screen:** behind the menu, the first floor of the seed shown pans by
(change the seed and the maze changes). Jingles play on the title, going
down the stairs, picking something up and dying; the hunter has its own
moan. A box at the top names what you just picked up and its new level.

**Save point:** the run is saved each time you reach a new floor. Switch off
whenever you like; the title then shows CONTINUE (with the depth and mode):
A resumes at the start of that floor with the HP, shield and upgrades you
arrived with (from any row but SEED), B on that first row starts a new run
instead. Dying or quitting from the pause
screen deletes the save, so death is still permanent.
On the title screen, A on the SEED row picks a new random seed, B restores the
last seed, and left/right step through seeds so you can share one.

**Upgrades** (all equally likely, picked by the floor seed; a second copy of a
flag upgrade gives a bonus):
Bombs +1, Wide (range +1; from the second Wide on, also +1 turn of fuse so
you can still outrun it), Spread (diagonals), Pierce (through blocks; level 2 also
through one wall), Cluster (extra small bombs), Remote (level 2: one bomb at a
time), Kick (level 2: slides further and over enemies), Heal, Shield, Torch.

**Floor modifiers** from depth 3 (depth 4 at 2X), on about half the floors:
Dark, Brittle, Crowded, Quiet (few enemies, the hunter comes sooner).

**Hearts:** a killed enemy drops a heart half the time (the hunter always
does), so fighting can pay for the damage it costs. **Tough enemies:** deep
floors stop adding enemies at the cap; past it, a growing share of them
(up to half) have one extra hit point and are drawn inverted. The first hit
turns them back to normal.

Every floor's entrance area is checked at generation: a soft block you would
have to bomb with no room to escape the blast is opened up.

**The hunter:** stay too long on a floor and it comes. The timer grows with the
distance to the stairs: 120 turns plus 3 per cell at 1X (about 250 on a
typical floor), 50 plus 2.5 per cell at 2X (about 160); the base is halved on
Quiet floors, and there is none in FREE. It is a flickering wraith that comes for you through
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

## Install on an original Arduboy (not FX)
The game needs no FX flash chip: the whole game, graphics included, sits in
the 32u4's own flash (about 21 KB of the 28 KB available), so it runs on the
original 2016 Arduboy, on an Arduboy FX and on homemade Leonardo/Pro Micro
builds with the standard pinout. Its save (best depths, run count, last seed)
uses 9 bytes of EEPROM at address `0x1B0` (`0x1A0` past the Arduboy2 system
area). Another game that writes the same bytes can wipe it: the game starts a
fresh record when its 2-byte `ZM` marker is missing.

Use a **data** USB cable (micro-USB on the original). Charge-only cables are
common and show no serial port at all.

### Option 1: build and upload from the Arduino IDE
1. Install the [Arduino IDE](https://www.arduino.cc/en/software) (1.8 or 2.x).
2. In *File > Preferences > Additional boards manager URLs* add
   `https://arduboy.github.io/board-support/package_arduboy_index.json`
   (or MrBlinky's
   [homemade package](https://github.com/MrBlinky/Arduboy-homemade-package),
   which also covers homemade builds and bundles the libraries).
3. *Tools > Board > Boards Manager*: install **Arduboy**.
4. *Sketch > Include Library > Manage Libraries*: install **Arduboy2**
   (by MLXXXp).
5. Get the whole sketch folder, not just the `.ino`: the IDE compiles every
   file next to it, and with the `.ino` alone it stops with
   `world.h: No such file or directory`. Download the repository as a zip:
   https://github.com/Zabin/ZabArduMaze/archive/refs/heads/main.zip
   and extract it. The IDE should show a tab for each of the 18 files.
6. Open `ZabArduMaze/ZabArduMaze.ino`, choose *Tools > Board > Arduboy*,
   choose the Arduboy's port, and press Upload. With the homemade package,
   pick *Arduboy* as the board and leave the flash-chip option at none.

`arduino-cli` does the same:
```bash
arduino-cli core install arduboy:avr --additional-urls https://arduboy.github.io/board-support/package_arduboy_index.json
```
```bash
arduino-cli lib install Arduboy2
```
```bash
arduino-cli compile --upload -p /dev/ttyACM0 --fqbn arduboy:avr:arduboy ZabArduMaze
```

### Option 2: upload a prebuilt `.hex`
Build the hex with `tools/build_hex.sh ZabArduMaze` (it lands in
`build/ZabArduMaze/ZabArduMaze.hex`) or with *Sketch > Export compiled Binary*
in the IDE. Then use any one of these:
- **[Arduboy Cloud](https://cloud.arduboy.com/)** in Chrome or Edge: connect
  the Arduboy and flash the `.hex` from the browser.
- **[Arduboy Python Utilities](https://github.com/MrBlinky/Arduboy-Python-Utilities)**
  (`uploader.py ZabArduMaze.hex`), which handles the bootloader reset itself
  and runs on Windows, macOS and Linux.
- **avrdude** by hand. The Arduboy only listens for an upload for about 8
  seconds after a reset into its bootloader. Opening the port at 1200 baud
  does that reset; the port may come back under a different name:
  ```bash
  stty -F /dev/ttyACM0 1200
  ```
  ```bash
  avrdude -p atmega32u4 -c avr109 -P /dev/ttyACM0 -b 57600 -D -U flash:w:build/ZabArduMaze/ZabArduMaze.hex:i
  ```
  On macOS the port is `/dev/cu.usbmodem*`, on Windows a `COM` port (use the
  IDE's Serial Monitor at 1200 baud, or the reset button, to start the
  bootloader).

### If the upload can't find the Arduboy
- Turn the Arduboy on: it does not appear on USB while switched off.
- If the port never appears, or disappears when the game starts, hold **UP**
  while switching on. This is the Arduboy2 *flashlight* mode: the screen goes
  white and the game doesn't start, but USB stays up, so the upload can go
  through.
- If that fails too, press the reset button on the back (a pin hole on the
  original) just as the IDE starts uploading, so the bootloader is waiting.
- On Linux, add yourself to the `dialout` group (or `uucp` on Arch) for
  access to `/dev/ttyACM0`, then log in again.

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
of the results dashboard, and `tools/playtest_page.py build/mc` (needs
matplotlib) rewrites the dashboard page in `docs/playtest/`.

Latest full batch (round 2 build: sealed pockets, scaled hunter timer, heart
drops, tough enemies; 5 000 runs per bot and mode; details and
recommendations in `docs/PLAYTEST.md`):
- **Generation:** 0 stuck or unreachable floors in 800 000.
- **Depth:** the player bot reaches median depth 7 at 1X and 4 at 2X (p90 18
  and 7; before round 2: 6 and 3, p90 12 and 5). With fog of war, 4 and 2.
- **Free play:** stuck runs fell from 7.5% to 0.04%, and deaths from 8.1% to
  3.6%, after the sealed-pocket fix.
- **Hunter:** comes on 7% of the player bot's floors at 1X and 25% at 2X
  (was 47%), and causes 2% and 4% of deaths.
- **Deaths:** pacers still cause 82% of floor 1-2 deaths at 1X; own bombs
  16% of deaths overall at 1X.
- **Upgrades:** Wide (+3.9 depth as a starting upgrade) and Spread (+3.0)
  gained most from heart drops, since they kill more. Wide is now over the
  +3 target. Bombs, Kick and Torch still measure flat (bot limits).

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
`expect-eeprom`, `expect-stack-free`, `expect-cpu-below`, `reset`, ...).

```bash
make -C emulator web-test
```
builds the browser player (Ardens compiled with Emscripten, fetched into
`build/deps/emsdk`) into one HTML file, `build/web/zabardumaze-emulator.html`,
and checks it in headless Chromium. Open the file to play; drop any other
Arduboy `.hex` on the screen to run it instead.

### Measured on the AVR build
- Flash 24 018 B of 28 672 B (the last 4 KB is the bootloader); the image ends
  at 0x5DD2.
- RAM 2 138 B of 2 560 B for data and bss. Lowest stack seen: 277 B above the
  data. All memory is static: no heap, no recursion (bomb chains use a queue),
  so deeper floors don't use more stack.
- Frame rate: the title, play and the pause info page hold 60 fps. The
  busiest screen tried (12 enemies, 8 bombs, items, a big blast and both
  message boxes) uses 88% of a frame at its worst. The pause map of a fully
  explored floor runs at about 58 fps.
- The Arduboy2 boot logo takes about 3 s, during which buttons are ignored.

### Known shortcuts
Things that were cut or not verified:
- **Checked on an original Arduboy:** it builds in the Arduino IDE and runs;
  sound volume, the fuse and hunter LED signals, the pause map and the
  floor change time are all fine. Not yet checked on the device: the faster
  drawing code, CONTINUE, the logo, and the title and pickup tunes. Frame
  rates are from the emulator.
- The stack margin comes from the emulated play paths, not from a worst-case
  static analysis.
- The emulator soak never reaches floor 2 (random play doesn't find the
  stairs), so deeper floors are covered only by the desktop tests
  (`make -C test`).
- Sound tests only check that a tone played, not its pitch.
- Under emulation the first seed is fixed for a given build (the ADC noise
  and button timing used for seeding are deterministic there) but changes
  whenever the code does. The hunter script therefore loads seed `6A37`
  through the save's "last seed" (`poke-eeprom`). Real hardware varies.
- Changing the seed on the title regenerates the maze behind the menu, which
  takes a few frames each time, so the menu briefly stalls.
- The entrance check for sealed pockets is an approximation: it searches for
  an escape from each soft block's blast with the starting fuse and range
  (Wide 1 to 3), not every upgrade combination.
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
| `ZabArduMaze/render.*` | What to draw: map, HUD, pause, title |
| `ZabArduMaze/screen.*` | Fast sprites, boxes and text on top of Arduboy2 |
| `ZabArduMaze/feedback.*` | LED, sound, flash and shake |
| `ZabArduMaze/save.*` | EEPROM best depth, runs, last seed, the run to continue |
| `ZabArduMaze/sprites.h` | Generated by `tools/gen_sprites.py` from ASCII art |
| `docs/DESIGN.md` | Design notes |
| `docs/PLAYTEST.md` | Playtest findings: upgrades, removed features, recommendations |
