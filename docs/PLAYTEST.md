# Playtest findings and recommendations

Measured with the Monte Carlo bots (`tools/mc_run.sh`, `test/montecarlo.cpp`)
and the bomb escape check (`test/mc --escape`). The bots plan perfectly and,
by default, see the whole map, so treat the numbers as a way to compare rules,
not as how people will do. "Per floor" means per floor played by the player
bot at 1X unless it says otherwise.

## Upgrades: do they help kill enemies, and are they safe?

### Kills and self-damage by starting upgrade
2 000 runs per row, player bot, 1X, before the fuse change:

| Upgrade | Kills / floor | Own-bomb hits / floor | Deaths / floor | Depth vs none |
|---|---|---|---|---|
| none | 0.35 | 0.084 | 12.9% | - |
| Spread | **0.52** | 0.111 | 11.0% | +1.2 |
| Wide | **0.51** | **0.166** | 11.5% | +0.4 |
| Shield | 0.42 | 0.103 | 11.4% | +0.9 |
| Cluster | 0.42 | 0.077 | 12.3% | +0.4 |
| Heal | 0.41 | 0.102 | 11.7% | +0.7 |
| Remote | 0.40 | 0.086 | 11.4% | +0.9 |
| Pierce | 0.38 | 0.082 | 12.8% | +0.1 |
| Bombs | 0.34 | 0.087 | 13.1% | -0.1 |
| Kick, Torch | 0.35 | 0.084 | 12.9% | 0 (bot can't use them) |

- **Spread and Wide are the killing upgrades:** each raises kills about 50%.
  Spread does it more safely.
- **Wide doubled own-bomb hits** even for a bot that plans every escape.
- **Bombs (+1 cap) and Pierce barely change anything for the bot.** The bot
  rarely wants two bombs out, and soft blocks rarely matter for kills. People
  may use a second bomb for traps and chains, so this is a soft signal.
- **Kick and Torch are not measured.** The bot never kicks and sees the whole
  map. They need hand playtesting.

### Blast range against the 3-turn fuse (your concern was right)
A bomb dropped on turn 0 explodes after you have made 3 moves. The escape
check drops a bomb on every floor tile of 2 000 generated floors per depth,
with no enemies, and counts the fewest moves to a tile outside the blast:

| Blast | Tiles covered | Escapable in 3 moves | in 4 | in 5 | Never (sealed pocket) |
|---|---|---|---|---|---|
| Basic (range 1) | 3.2 | 98% | 98% | 98% | 2% |
| 1 Wide (range 2) | 4.8 | 97% | 97% | 97% | 3% |
| 2 Wide (range 3) | 5.7 | **83%** | 97% | 97% | 3% |
| 3 Wide (range 4) | 6.3 | **83%** | 88% | 96% | 4% |
| Spread 1 or 2 | 4.3-4.7 | 98% | 98% | 98% | 2% |
| 1 Wide + Spread | 5.8 | 97% | 97% | 97% | 3% |

(Depths 1, 4 and 8 agree within 1.5 points.)

- Corridors turn every 2 tiles, because cells are 2 tiles apart. A range-2
  blast can almost always be dodged round a corner in 3 moves.
- From range 3, one drop spot in six can't be outrun on a 3-turn fuse.
- Range 3 needs a fuse of 4 and range 4 a fuse of 5.

### Fuse rules played out (player bot, 1X, start with N Wide, 2 000 runs each)

| Rule | Wide | Median depth | Kills / floor | Own hits / floor | Deaths / floor | Stuck floors |
|---|---|---|---|---|---|---|
| Old: fuse always 3 | 1 | 7 | 0.51 | 0.17 | 11.5% | 2.0% |
| Old | 2 | **3** | 0.31 | **0.67** | 21.6% | 10.8% |
| Old | 3 | **3** | 0.42 | **0.65** | 20.1% | 11.4% |
| **New: +1 fuse per Wide after the first** | 1 | 8 | 0.55 | 0.13 | 11.0% | 1.1% |
| New | 2 | 8 | 0.58 | 0.14 | 11.4% | 1.1% |
| New | 3 | 8 | 0.72 | 0.17 | 11.1% | 1.0% |
| Alternative: +1 fuse for every Wide | 1 | 7 | 0.45 | 0.12 | 11.8% | 1.3% |
| Alternative | 2 | 7 | 0.54 | 0.15 | 11.9% | 1.1% |
| Alternative | 3 | 7 | 0.60 | 0.15 | 12.5% | 1.0% |

With the old rule, a second Wide was a trap. Own-bomb hits went up four
times, and the run lasted 3 floors instead of 7. **The game now uses the new
rule** (`playerFuse()` in `bombs.cpp`, `WIDE_FUSE_FREE` in `config.h`).

The alternative, a longer fuse from the first Wide, is worse: enemies walk
out of the blast before it goes off, so it kills less. The longer fuse is
the trade-off for the longer reach, and it only comes once the reach needs it.

## Features removed or kept

| Feature | Decision | Why |
|---|---|---|
| Flooded floors / water | **Removed** | After the softlock fix, Flooded floors played like plain ones (19.0% vs 17.3% deaths per floor at 1X). The only effect was "no bombs here". It cost 298 B of flash, a sprite pair and the last free tile type (2-bit tiles: value 3 is now free for something with more play in it). Modifiers now come on half the floors from depth 3. |
| Float maths in sound | **Removed** | `BeepPin1::freq()` takes a float. Called with a value only known at run time, it pulled in about 1 KB of floating-point library. Replaced with an integer helper. |
| Arduino `random()` | **Removed** | Replaced with a 16-bit xorshift kept apart from the map PRNG, so effects can never change a seeded run. |
| Dark, Torch | Kept | Only matter with fog of war, which the default bot doesn't have. Small code. Fog alone halves the bot's depth, so light is worth having. |
| Kick (upgrade and kicker enemy) | Kept, needs hand testing | The bot never kicks, so its value is unknown. About 300-400 B. Candidate to cut if flash gets tight. |
| Quiet | Kept, retune (see below) | Fewest deaths at 1X, but harsh at 2X. |

Flash went from 21 838 B to 20 014 B (of 28 672). RAM is unchanged at
2 147 B of data. RAM, not flash, is the tight budget, with about 300 B of
stack headroom.

## Other lessons, with recommendations

In order of value for effort:

1. **Show the blast before you drop.** Own bombs cause 14% of deaths at 1X,
   and 22% from depth 10, where the player has more upgrades. A preview of
   the would-be blast (a dither over its tiles while A is held, drop on
   release) costs little flash and no RAM.
2. **Sealed pockets.** 2-4% of floor tiles have no escape at all from your
   own bomb: short dead ends closed by a soft block. Every stuck free-play
   run had Wide. With the new fuse rule that fell from 25% to 8% of free-play
   runs, but the pockets remain. Fix in generation: no soft block at the
   mouth of a dead end shorter than the blast. Or make the first blast of a
   floor that would hit you in a sealed pocket do no damage.
3. **The 2X hunter arrives on 47% of floors.** Its 120-turn timer is about
   the median floor time (112 turns). On Quiet floors at 2X the timer is 60
   turns: the hunter comes on 93% of them and Quiet's stuck rate is 9.8%.
   Scale the timer with the stairs distance (for example 60 + 1.5 × path
   length), or don't halve it on Quiet at 2X.
4. **HP only goes down.** About 0.4 HP is lost per floor at 1X and 0.8-1.1
   at 2X, and the only healing is a random item. Give a heart back on every
   3rd floor down, or for kills (next point).
5. **Kills aren't rewarded.** 0.35 kills per floor; killing is a cost, not a
   goal. A small reward (a heart per N kills, or kills delaying the hunter)
   would make Spread and Wide fun as well as useful.
6. **Pacers cause 86% of floor 1-2 deaths at 1X.** They charge in straight
   lines with no warning. Show their facing (a one-pixel eye), or spawn
   them further from the start on floor 1.
7. **Items are rarely worth the trip.** 1.5 are offered per floor and 0.43
   picked up, because they sit in dead ends off the way to the stairs. Put
   one item on or next to the stairs path.
8. **Fog of war halves depth** (median 6 → 3 at 1X), so knowing the map
   matters. A pause-screen minimap drawn from `seenBits` at 2 px a tile
   (62 × 62) needs no extra RAM.
9. **2X spikes at depth 3.** Stalkers arrive (their first depth is halved at
   2X), enemy count reaches 6, and modifiers start, all on the same floor.
   Stagger them: modifiers from depth 4 at 2X, or stalkers from depth 4.
10. **The difficulty plateaus.** From about depth 16, the enemy count hits its
    cap of 10 and floors don't get harder. If long runs should end, scale
    something past the cap: enemy speed, armoured share, or the hunter timer.
11. **Bombs (+1) is the weakest upgrade for the bot.** If hand testing agrees,
    fold it into Cluster or Remote level 2, or make the second bomb fuse
    independently (drop, walk, drop: a trap line).

## Round 2 results

Implemented: 2 (sealed pockets), 3 (hunter timer scaled with the stairs
distance), 4 and 5 (a killed enemy drops a heart half the time, the hunter
always), 8 (pause map, 494 B flash, 1 B RAM), 9 (modifiers from depth 4 at
2X), 10 (tough enemies past the cap). Recommendation 6 became animation for
every actor rather than a facing pixel; 7 was left as is. Full batch, 5 000
runs per bot and mode, compared with the previous batch:

| | Before | After |
|---|---|---|
| Player bot, 1X: median depth (p90) | 6 (12) | 7 (18) |
| Player bot, 2X: median depth (p90) | 3 (5) | 4 (7) |
| With fog, 1X / 2X median | 3 / 1 | 4 / 2 |
| Free play: stuck / dead runs | 7.5% / 8.1% | 0.04% / 3.6% |
| Hunter appears, 1X / 2X floors | 9.5% / 47% | 7.1% / 25% |
| Hunter share of deaths, 1X / 2X | 4.5% / 9.2% | 2.4% / 3.9% |
| Kills per floor, 1X | 0.35 | 0.67 |
| Own-bomb share of deaths, 1X / 2X | 15% / 8% | 16% / 12% |
| Wide / Spread as a starting upgrade | +1.2 / +1.5 | +3.9 / +3.0 |

Kills now come with a reward, so the kill upgrades are worth much more:
Wide crosses the "+3 depth" target. Long runs got longer (p90 12 → 18 at
1X): tough enemies past the cap don't offset the extra hearts.

Next recommendations:
1. **Trim the heart drop** if long runs feel too easy by hand: 1 in 3
   instead of 1 in 2, or no drops above max HP + 1. That also pulls Wide
   back under +3.
2. **Pacers** still cause 82% of floor 1-2 deaths at 1X. If the animation
   doesn't help human players read them, spawn them further from the start
   on floor 1.
3. **Blast preview** (recommendation 1) is still open; own bombs are now a
   slightly larger share of deaths, because other causes fell.
4. The free-play stuck runs left (2 in 5 000) and the 1X/2X "stuck" runs
   are the bot hitting its turn cap with the hunter out, not sealed floors.

## Check on the current build (Dec 22 2026)

The whole `tools/mc_run.sh` set again on `main` at `d536ccb` (after the
review and refactor, PR #3), 2 000 runs per bot and mode: the player bot
reaches median depth 7 (p90 19) at 1X and 4 (p90 7) at 2X, the hunter
comes on 7% and 25% of floors, and 0 of 800 000 floors are stuck or
unreachable, the same as round 2. Wide (+3.8) is still over the +3
target, and Bombs, Kick and Torch still measure flat. Charts and every
table: [playtest/README.md](playtest/README.md).
