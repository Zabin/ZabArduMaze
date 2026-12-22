# Arduboy bomb-maze roguelike: design plan

## Context
The user wants an open-ended game for the Arduboy (ATmega32u4: 2.5 KB RAM with a 1 KB framebuffer, so ~1.4 KB free; ~28 KB usable flash; 128x64 1-bit OLED; RGB LED; piezo).
After brainstorming we settled on a **turn-based, seeded, procedurally generated maze roguelike with Bomberman-style bombs**. It's a pure depth chase: no story, the goal is to get deeper than last time.
This document captures the design decisions. The first playable version is in `ZabArduMaze/`; see "Differences from the original plan" at the end.

## Core rules
- Turn-based: enemies, fuses and timers advance only when the player acts. LED and sound effects run in real time on top.
- Floors are generated from `runSeed + depth`, so the same seed gives the same floor (shareable and daily seeds).
- Difficulty setting: **0 = free play** (no enemies), **1x = normal**, **2x = hard**. It multiplies the depth curve.
- Player HP: small pool (~3). Own blasts cost 1, enemy contact costs 1, with a few invulnerability turns (blinking sprite) after a hit.
- Fog of war with a light radius. Remembered tiles are drawn dithered.
- EEPROM: best depth per difficulty, total runs, last seed.

## Maze generation
- Map 31x31 tiles, 2 bits each (floor, hard wall, soft wall), ~240 B. Visited bitmap ~120 B.
- Maze cells on odd coordinates: 15x15 = 225 cells, so a cell index fits in 1 byte.
- 16-bit xorshift PRNG seeded from `runSeed + depth * oddConstant`.
- Steps:
  1. Fill with hard wall. Carve with an **iterative backtracker**, which gives the winding corridors we chose. The explicit stack (<=225 B) and BFS queue reuse the scratch buffer that later holds the visited/scent data.
  2. Braid: open ~15-25% of dead ends to make loops.
  3. Carve 2-4 rooms (3x3 to 3x5).
  4. Convert some walls and corridor tiles to soft blocks. These are always bombable, so they never softlock you.
  5. BFS from the start: stairs go on the farthest cell. Upgrades go in dead ends. Enemies spawn beyond a safe radius (smaller at 2x).
  6. Floor modifier (dark, brittle, crowded, quiet, or none on half the floors) from a few bits of the seed hash, from depth 3 (depth 4 at 2X, so it doesn't land on the same floor as stalkers and the 6-enemy step). Flooded (water tiles where bombs fizzle) was removed: after its softlock fix it played like a plain floor, and it cost code and the last free tile type.
- View: 8x8 tiles, 16x8 viewport, scrolling and clamped to the map.

## Bombs
- Drop on your tile, step off. Fuse = 3 player turns. From the second Wide upgrade on, each Wide also adds a turn of fuse, so the bigger blast can still be outrun (`playerFuse()` in bombs.cpp).
- **Cap on simultaneous bombs**, starting at 1. There is no finite supply. The cap is raised by an upgrade.
- Blast: plus shape, range 1. Hard walls stop it. Soft blocks are destroyed and stop that arm. It damages the player, enemies, items and other bombs.
- Chain reactions resolve through a small queue (depth limit ~8).
- Fuse feedback: **RGB LED blinks and piezo ticks**, both faster at 2 turns and at 1 turn left.
- Explosion feedback: **LED flash, noise burst**, one inverted flash frame and a short screen shake. The flash is orange, or red if the blast hurt you.
- State per bomb: x, y, fuse, flags (~4 B). The player's loadout is ~2 B of flags and counters.

## Upgrades
- **All upgrades equal weight**, chosen at random from the floor seed.
- Pool: bomb cap +1, wide (+1 range), spread (diagonals), pierce, cluster (3 small bombs), remote (detonate on button press), kick, heal, shield (absorbs one hit), torch (more light radius).
- **Duplicates give a small bonus:**
  - Stackables (cap, wide): just stack, up to a cap.
  - Remote twice: detonate one bomb at a time instead of all at once (finer control).
  - Kick twice: kicked bombs pass over enemies / travel further.
  - Pierce twice: pierces hard walls for 1 tile.
  - Spread twice: diagonal arms gain +1 range.
  - Cluster twice: 4 bombs instead of 3.
  - Shield, heal and torch: stack normally (extra charge, overheal to max+1, longer burn).
- Store as small counters (2 bits each) rather than flags, so the bonus logic is one comparison.

## Enemies
- They act once per player turn (some every 2nd turn). ~4 B each, cap ~12 live.

| Enemy | First depth (1x) | Behavior |
|---|---|---|
| Pacer | 1 | Walks straight, reverses at walls/bombs. 1 hit |
| Wanderer | 3 | Random turn at junctions |
| Stalker | 5 | Follows freshest scent tile within sight, else paces |
| Armored | 7 | First blast stuns, second kills. Pierce kills outright |
| Splitter | 9 | Splits into 2 pacers on death |
| Kicker | 11 | Kicks adjacent bombs away |
| Bomber | 13 | Drops its own bombs and flees them |
| Hunter | timer | Spawns at the entrance (or the stairs if the player is on the entrance) after N turns, slow, relentless. N = 120 + 3 per stairs-path cell at 1X, 50 + 2.5 per cell at 2X; base halved on Quiet |

- Difficulty multiplier d: d=0 means no enemies. Otherwise first-depth thresholds are divided by d, and enemy count (~base + depth*k*d, capped at 12) and speed scale with d.
- Scent trail: a decaying value per tile near the player (reusing the scratch buffer), so stalkers don't need pathfinding.

## RAM budget (approx.)
Map 240 B + visited 120 B + scent/scratch 240 B + enemies 48 B + bombs ~32 B + player/loadout/floor state ~40 B = ~720 B, leaving headroom for the stack.

## Implementation approach (when building starts)
- Arduboy2 library in C++ (Arduino IDE or PlatformIO), tested in an emulator (ProjectABE), then flashed to the device.
- Files to create (new project): `BombMaze.ino` (game loop/states), `maze.h/.cpp` (PRNG, generation, BFS), `bombs.h/.cpp`, `enemies.h/.cpp`, `render.h/.cpp` (viewport, fog, sprites), `feedback.h/.cpp` (LED + sound), `save.h/.cpp` (EEPROM).
- Build order:
  1. PRNG + maze generation + scrolling grid movement
  2. Fog of war and light radius
  3. Bombs, blasts, soft blocks, chains, LED/sound feedback
  4. Pacer enemy, HP and i-frames, stairs and depth counter, EEPROM best depth
  5. Upgrade drops and duplicate bonuses
  6. Remaining enemies, difficulty setting, floor modifiers, polish

## Verification
- Build with `avr-size` checks after each step: RAM (data+bss) leaves stack headroom, flash under ~28 KB.
- Generator test over many seeds (host-side C++ build of `maze.cpp`, or an emulator debug mode): every floor is connected, the stairs are reachable once soft blocks count as passable, the stairs are at least a minimum distance away, and generation is deterministic per seed.
- Play test in the emulator at each difficulty: free play has no enemies, chain reactions resolve, fuse LED/tick timing reads well, and a duplicate upgrade applies its bonus.
- Final test on hardware for LED, sound and frame rate. Done on an original Arduboy: it runs; sound volume, fuse and hunter LEDs, the pause map and floor changes are all fine. Frame rate in the busiest scenes measured in the emulator only: 60 fps (see the README).

## Differences from the original plan
- **Scent trail:** a 24-step ring buffer of the player's last positions instead of a decaying value per tile. Stalkers step onto the freshest trail tile next to them. It costs 49 bytes and no per-turn decay pass.
- **Blast overlay:** stored in the generation scratch buffer, which is free during play.
- **Fuse:** a bomb skips its first tick on the turn it is placed, so the player gets 3 full moves to escape. With the remote upgrade the fuse is 8 turns as a fallback.
- **Hunter:** drifts through walls toward the player (a wraith), every 3rd turn at 1x and every 2nd at 2x, with 3 HP. It flickers so it reads as unlike other enemies. Warned 30 turns ahead (purple LED pulse, low tone, blinking `!` on the HUD); its arrival has a purple LED, a falling three-note moan, a shake and a "SOMETHING STIRS" banner.
- **Shield:** each shield pickup adds one charge (up to 3), rather than a level.
- **Pacers:** turn at walls and only reverse at dead ends, so they follow winding corridors instead of jittering back and forth.

## Round 2 changes (from the playtest recommendations)
- **Sealed pockets:** after decoration, generation checks each soft block
  next to the entrance area. For each tile you could bomb it from, it
  searches (BFS in an 11×11 window, fuse-turn depth) for a tile outside the
  blast, for Wide 1 to 3 with Spread. Other soft blocks count as broken,
  except in the area reachable from the start without bombing, where only
  open floor counts. A block with no escape becomes floor. Up to 3 passes.
  Reuses `scratch` and `seenBits`; no new RAM.
- **Hunter timer** scales with `FloorInfo::stairsDist` (the BFS distance to
  the stairs, soft counted as open).
- **Heart drops:** a killed enemy queues a drop (hunter always, others 1 in
  2, map PRNG so seeds replay); drops become Heal items after the blast
  resolves, if the tile has no item. Up to 4 per blast.
- **Tough enemies:** spawns past the enemy cap (`MAX_SPAWN`) get +1 HP and
  `EF_TOUGH` with chance min(50%, 5% per enemy over the cap). Drawn
  inverted; the first hit clears the flag.
- **Animation:** every actor has a second frame (`*_2` in
  `tools/gen_sprites.py`), swapped every 16 frames with a per-tile offset;
  blasts flicker every 4. About 220 B flash.
- **Pause map:** while paused, DOWN toggles a 62×62 map (2 px a tile) of seen
  tiles, the stairs once seen and the blinking player. 494 B flash, 1 B RAM.

## Save point (suspend)
- Written at the start of every floor (`runSaveWrite()` after
  `worldNewFloor()`): seed, mode, depth, HP, shield, torch and upgrade levels,
  19 bytes at EEPROM 0x1C0. Floors are rebuilt from the seed, so nothing else
  is stored. `EEPROM.put` only rewrites changed bytes.
- The title's first row becomes CONTINUE Dn while a save exists: A resumes,
  B starts a new run. Death and quitting from pause delete it (permadeath
  kept; the user chose suspend-only over checkpoints).
- A on the title resumes from every row but SEED, so changing MODE or SOUND
  can't replace a suspended run by accident. Only B on the first row does.
- A saved run with values no run can have (another sketch wrote over the
  EEPROM) is not offered.
- All buttons are read from one snapshot per frame (`held()` and
  `justPressed()`). Arduboy2's `pressed()` reads the pins again, so mixing the
  two once made a quit with A+B start a new run.

## Polish round (title, toasts, jingles)
- **Logo:** 128×24 bitmap (`tools/gen_logo.py` → `logo.h`, 384 B): hollow
  letters like maze corridors, a bomb for the O, a spark flickering on the
  fuse. Drawn on a black band: the backdrop inside the hollow letters was
  too busy, and a 1-pixel halo didn't fix it.
- **Title backdrop:** the title seed's first floor, generated when the seed
  changes, drawn with the dim wall sprites and panning in a slow
  Lissajous path, with a bat flapping across. Menu rows moved to 8 px
  spacing below the logo.
- **Pickup toast:** a boxed name and new level (`fbToast`, 80 frames) that
  slides down from the top of the map.
- **Jingles:** `Note` lists in flash with a one-pointer player in
  `fbFrame()`; the hunter's moan moved onto it. An explosion's noise burst
  silences a tune but it keeps time.
- Cost: about 1.5 KB flash (logo 384 B), 6 B RAM.
