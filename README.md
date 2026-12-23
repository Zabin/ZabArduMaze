# ZabArduMaze
A bomb-maze roguelike for the [Arduboy](https://www.arduboy.com/). On screen it
calls itself **BOMBMAZE**.

![Floor 10: bombing enemies, picking up the hearts they drop and taking the stairs](docs/img/gameplay.gif)

Find the stairs, go as deep as you can, and don't stand next to your own bombs.
Every floor is a new maze built from the run's seed, so the same seed always
gives the same floors. It is turn-based: enemies and fuses only move when you do.

- Eight kinds of enemy, ten upgrades that stack, and floors with a twist
- Three modes: FREE (no enemies), 1X and 2X
- Seeds you can share, and a run you can switch off and continue
- Sound, and an LED that blinks faster as a fuse runs down
- Runs on the original 2016 Arduboy and the Arduboy FX; no FX chip needed

**[Download ZabArduMaze.hex](https://github.com/Zabin/ZabArduMaze/releases/latest/download/ZabArduMaze.hex)**
and see [how to install it](#install-on-an-arduboy).

![Title, a Crowded floor 6, picking up Wide, a blast on floor 10, the hunter arriving, the pause screen, the floor map, CONTINUE and death](docs/img/screens.png)

## Play
| Button | Action |
|---|---|
| D-pad | Move one tile (hold to repeat). Walking into a bomb kicks it if you have Kick |
| A | Drop a bomb. It goes off after 3 turns |
| B (tap) | Wait a turn, or detonate with Remote |
| B (hold) | Pause: seed, floor and upgrades. While holding B, DOWN switches to the floor map (what you have seen, the stairs once found) and A quits the run |

You have three hearts. A blast or an enemy costs one, your own bombs included.
Bombs break the crossed blocks and open shortcuts; solid walls stop the blast.

**Modes:** FREE (no enemies), 1X (normal), 2X (hard: more enemies, sooner, faster).

**Title screen:** on the SEED row, A picks a new random seed, B restores the
last one, and left/right step through seeds so you can share one. The maze
drifting behind the menu is the first floor of the seed shown.

**Save point:** the run is saved each time you reach a new floor. Switch off
whenever you like; the title then shows CONTINUE (with the depth and mode):
A resumes at the start of that floor with the HP, shield and upgrades you
arrived with (from any row but SEED), B on that first row starts a new run
instead. Dying or quitting from the pause screen deletes the save, so death is
still permanent.

### Enemies
| | Enemy | From floor (1X / 2X) | What it does |
|---|---|---|---|
| ![](docs/img/icons/pacer.png) | Pacer | 1 / 1 | Walks straight, turns at walls |
| ![](docs/img/icons/wanderer.png) | Wanderer | 3 / 2 | Takes a random way at junctions |
| ![](docs/img/icons/stalker.png) | Stalker | 5 / 3 | Follows your trail |
| ![](docs/img/icons/armored.png) | Armored | 7 / 4 | The first blast only stuns it, unless you have Pierce. Slow at 1X |
| ![](docs/img/icons/splitter.png) | Splitter | 9 / 5 | Splits into two pacers |
| ![](docs/img/icons/kicker.png) | Kicker | 11 / 6 | Kicks bombs away |
| ![](docs/img/icons/bomber.png) | Bomber | 13 / 7 | Drops bombs of its own |
| ![](docs/img/icons/hunter.png) | Hunter | any | Comes through the walls if you stay too long. Takes 3 hits |

**Hearts:** a killed enemy drops a heart half the time (the hunter always
does), so fighting can pay for the damage it costs.

**Tough enemies:** deep floors stop adding enemies at a cap; past it, a growing
share of them (up to half) have one extra hit point and are drawn inverted. The
first hit turns them back to normal.

**The hunter:** the time you have grows with the distance to the stairs, about
250 turns on a typical floor at 1X and 160 at 2X (less on Quiet floors, and it
never comes in FREE). 30 turns before it arrives, the LED pulses purple, a low
tone sounds and a `!` blinks at the right of the screen. Then "SOMETHING STIRS",
and it comes in at the entrance, or up the stairs if you are standing on the
entrance. It moves every 3rd turn (every 2nd at 2X).

### Upgrades
All are equally likely, and picked by the seed. A box at the top of the screen
names what you just picked up.

| | Upgrade | Effect | More copies |
|---|---|---|---|
| ![](docs/img/icons/cap.png) | Bombs | One more bomb at a time | Up to 6 bombs |
| ![](docs/img/icons/wide.png) | Wide | Blast reaches one tile further | Up to 4 tiles; each extra copy also adds a turn of fuse, so you can still outrun it |
| ![](docs/img/icons/spread.png) | Spread | Blast goes diagonally too | Diagonals reach 2 tiles |
| ![](docs/img/icons/pierce.png) | Pierce | Blast goes on through blocks and kills armored enemies | Also through one wall |
| ![](docs/img/icons/cluster.png) | Cluster | Two small extra bombs | Three |
| ![](docs/img/icons/remote.png) | Remote | B sets off your bombs (they go off by themselves after 8 turns) | One bomb at a time, oldest first |
| ![](docs/img/icons/kick.png) | Kick | Walk into a bomb to slide it 4 tiles | Slides until something stops it, and over enemies |
| ![](docs/img/icons/heal.png) | Heart | One heart back, or a 4th if you are full | |
| ![](docs/img/icons/shield.png) | Shield | Takes the next hit for you | Up to 3 |
| ![](docs/img/icons/torch.png) | Torch | See 2 tiles further for 80 turns | Adds 80 turns |

### Floor modifiers
From floor 3 (floor 4 at 2X), about half the floors have one. It is named on
the DEPTH screen: **Dark** (you see less), **Brittle** (many more blocks to
bomb), **Crowded** (more enemies) or **Quiet** (few enemies, but the hunter
comes sooner).

## Install on an Arduboy
The game needs no FX flash chip: all of it, graphics included, sits in the
32u4's own flash (24 KB of the 28 KB available). It runs on the original
Arduboy, on an Arduboy FX and on homemade Leonardo/Pro Micro builds with the
standard pinout.

Use a **data** USB cable (micro-USB on the original). Charge-only cables are
common and show no serial port at all.

### Option 1: upload the ready-made `.hex`
Download
[ZabArduMaze.hex](https://github.com/Zabin/ZabArduMaze/releases/latest/download/ZabArduMaze.hex)
from the [latest release](https://github.com/Zabin/ZabArduMaze/releases/latest),
then use any one of these:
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
  avrdude -p atmega32u4 -c avr109 -P /dev/ttyACM0 -b 57600 -D -U flash:w:ZabArduMaze.hex:i
  ```
  On macOS the port is `/dev/cu.usbmodem*`, on Windows a `COM` port (use the
  IDE's Serial Monitor at 1200 baud, or the reset button, to start the
  bootloader).

### Option 2: build and upload from the Arduino IDE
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

### Save data
Best depths, run count and last seed take 9 bytes of EEPROM at address `0x1B0`
(`0x1A0` past the Arduboy2 system area), and the run to continue 19 bytes at
`0x1C0`. Another game that writes the same bytes can wipe them: the game starts
a fresh record when its 2-byte `ZM` marker is missing.

## Credits
- [Arduboy2](https://github.com/MLXXXp/Arduboy2) library by Scott Allen and the
  Arduboy contributors (BSD 3-clause)
- [Arduino AVR core](https://github.com/arduino/ArduinoCore-avr), LGPL 2.1
- [Ardens](https://github.com/tiberiusbrown/Ardens) emulator by Peter Brown
  (MIT), used for the tests, the browser player and the pictures here

# For developers
The sketch is in `ZabArduMaze/` and needs only the Arduboy2 library. To build
the `.hex` with plain `avr-gcc`, the way the Arduino IDE does:
```bash
tools/build_hex.sh ZabArduMaze
```
It lands in `build/ZabArduMaze/ZabArduMaze.hex`.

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
scale (100 000 floors per depth) and the worst seeds. It takes about
an hour on 4 cores; `RUNS=500 tools/mc_run.sh` is a quick version.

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

### Playtest results
On the current build the player bot reaches median depth 7 at 1X and 4 at 2X,
and none of 800 000 generated floors was stuck. The
[playtest dashboard](docs/playtest/README.md) has the charts and numbers, the
full tables are in [docs/playtest/report.md](docs/playtest/report.md), and the
findings and the changes made because of them in
[docs/PLAYTEST.md](docs/PLAYTEST.md).

![Share of runs still going at each depth](docs/playtest/survival.png)

## Emulator
The real compiled `.hex` runs on [Ardens](https://github.com/tiberiusbrown/Ardens)
(an ATmega32u4 Arduboy emulator by Peter Brown, MIT licence, pinned at commit
`5653e15`). Needs `gcc-avr`, `avr-libc`, `cmake` and a C++17 compiler; the AVR
core, Arduboy2 and Ardens are fetched into `build/deps/` on first use.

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

```bash
tools/readme_pics.sh
```
remakes the pictures in this README. The gameplay at the top is a bot run
replayed as button presses on the emulated Arduboy (`tools/gameplay_gif.py`).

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
- The emulator tests never reach floor 2 (random play doesn't find the
  stairs), so deeper floors are checked automatically only on the desktop
  (`make -C test`). The replayed run in the pictures above does go to floor 11
  on the emulated Arduboy, but only its screens were looked at.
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
