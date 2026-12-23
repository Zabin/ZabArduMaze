# ZabArduMaze: playtest dashboard

Monte Carlo bots on commit `d536ccb`, 2026-12-22, 2,000 runs per bot and mode. Made by `tools/mc_run.sh` then `tools/playtest_page.py build/mc`. Every table is in [report.md](report.md); what the numbers mean, and the changes made because of them, are in [../PLAYTEST.md](../PLAYTEST.md). The bots never kick and, unless fog is on, see the whole map, so use the numbers to compare versions of the game, not to predict how a person will do.

## At a glance

| Bot | Mode | Depth: median (p90) | Best | Died | Stuck |
|---|---|---|---|---|---|
| runner | FREE | **60** (60) | 60 | 0.2% | 0.05% |
| player | FREE | **60** (60) | 60 | 3.2% | 0.10% |
| runner | 1X | **2** (5) | 10 | 100.0% | 0.00% |
| player | 1X | **7** (19) | 60 | 93.8% | 6.15% |
| runner | 2X | **1** (3) | 6 | 100.0% | 0.00% |
| player | 2X | **4** (7) | 21 | 94.2% | 5.85% |
| player, fog of war | 1X | **4** (7) | 21 | 77.6% | 22.35% |
| player, fog of war | 2X | **2** (3) | 7 | 71.9% | 28.10% |

| Design target | Result | |
|---|---|---|
| 1x player bot: median depth 6-10 | 7.0 | met |
| 1x: under 5% of deaths on floor 1 | 1% | met |
| 2x median about half of 1x (0.35-0.65) | 0.57 | met |
| 1x: own-bomb deaths under 20% | 18% | met |
| 1x: hunter under 10% of deaths | 3% | met |
| 2x: own-bomb deaths under 20% | 13% | met |
| 2x: hunter under 10% of deaths | 4% | met |
| No upgrade worth more than +3 mean depth alone | over: wide | missed |
| No upgrade that does nothing (delta within noise) | flat: bombs, kick, torch | missed |
| Generation: no stuck or unreachable floors | 0 of 800000 | met |

The bots stop at depth 60, so a FREE run that reaches 60 was still going.

## How deep runs get

![Share of runs still going at each depth](survival.png)

## What kills you

![Causes of death by depth, player bot at 1X](deaths.png)

## The hunter

| Bot | Mode | Floors where it came | Share of deaths | Turns on a floor: median (p90) |
|---|---|---|---|---|
| player | 1X | 7% | 3% | 118 (214) |
| player | 2X | 25% | 4% | 116 (188) |

## Upgrades

![Depth gained by each starting upgrade](upgrades.png)

Kick and Torch measure flat because the bot never kicks and sees the whole map.

## Floor generation

800,000 generated floors checked; 0 with the stairs out of reach.
