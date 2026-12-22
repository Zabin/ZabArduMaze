# Monte Carlo playtest report

## Targets

| Target | Result | |
|---|---|---|
| 1x player bot: median depth 6-10 | 7.0 | pass |
| 1x: under 5% of deaths on floor 1 | 1% | pass |
| 2x median about half of 1x (0.35-0.65) | 0.57 | pass |
| 1x: own-bomb deaths under 20% | 18% | pass |
| 1x: hunter under 10% of deaths | 3% | pass |
| 2x: own-bomb deaths under 20% | 13% | pass |
| 2x: hunter under 10% of deaths | 4% | pass |
| No upgrade worth more than +3 mean depth alone | over: wide | **miss** |
| No upgrade that does nothing (delta within noise) | flat: bombs, kick, torch | **miss** |
| Generation: no stuck or unreachable floors | 0 of 800000 | pass |

## A. Depth reached

| Bot | Mode | Runs | Median | p25-p75 | p90 | Max | Dead | Stuck | Stuck: hunter / other |
|---|---|---|---|---|---|---|---|---|---|
| wanderer | Free | 2000 | 1.0 | 1-1 | 1 | 1 | 100% | 0% | 0 / 0 |
| wanderer | 1x | 2000 | 1.0 | 1-1 | 1 | 1 | 100% | 0% | 0 / 0 |
| wanderer | 2x | 2000 | 1.0 | 1-1 | 1 | 1 | 100% | 0% | 0 / 0 |
| runner | Free | 2000 | 60.0 | 60-60 | 60 | 60 | 0% | 0% | 0 / 1 |
| runner | 1x | 2000 | 2.0 | 1-3 | 5 | 10 | 100% | 0% | 0 / 0 |
| runner | 2x | 2000 | 1.0 | 1-2 | 3 | 6 | 100% | 0% | 0 / 0 |
| player | Free | 2000 | 60.0 | 60-60 | 60 | 60 | 3% | 0% | 0 / 2 |
| player | 1x | 2000 | 7.0 | 5-12 | 19 | 60 | 94% | 6% | 123 / 0 |
| player | 2x | 2000 | 4.0 | 3-5 | 7 | 21 | 94% | 6% | 117 / 0 |

With fog of war (player bot knows only what it has seen):

- 1x: median 4.0 (full map 7.0), p90 7, dead 78%, stuck 22%
- 2x: median 2.0 (full map 4.0), p90 3, dead 72%, stuck 28%

## B. Death causes (player bot)

**1x**

| Depth | Deaths | pacer | wanderer | stalker | armored | splitter | kicker | bomber | hunter | own_bomb | enemy_bomb |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1-2 | 101 | 82% | 0% | 0% | 0% | 0% | 0% | 0% | 5% | 13% | 0% |
| 3-5 | 448 | 37% | 20% | 28% | 0% | 0% | 0% | 0% | 1% | 14% | 0% |
| 6-9 | 647 | 21% | 10% | 38% | 12% | 1% | 0% | 0% | 2% | 16% | 0% |
| 10+ | 680 | 22% | 6% | 19% | 12% | 6% | 6% | 2% | 4% | 23% | 0% |
| all | 1876 | 28% | 10% | 27% | 9% | 3% | 2% | 1% | 3% | 18% | 0% |

**2x**

| Depth | Deaths | pacer | wanderer | stalker | armored | splitter | kicker | bomber | hunter | own_bomb | enemy_bomb |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1-2 | 350 | 50% | 29% | 0% | 0% | 0% | 0% | 0% | 9% | 11% | 0% |
| 3-5 | 1120 | 17% | 13% | 44% | 8% | 2% | 0% | 0% | 3% | 13% | 0% |
| 6-9 | 337 | 17% | 10% | 26% | 12% | 8% | 9% | 2% | 1% | 14% | 0% |
| 10+ | 76 | 21% | 8% | 22% | 12% | 11% | 5% | 4% | 9% | 8% | 0% |
| all | 1883 | 23% | 15% | 32% | 8% | 3% | 2% | 1% | 4% | 13% | 0% |

## C. Hunter pressure

| Bot | Mode | Floors | Hunter appeared | Share of deaths | Turns/floor median | p90 | Timer (median) | Floors at timer |
|---|---|---|---|---|---|---|---|---|
| wanderer | 1x | 2000 | 0.4% | 0% | 65.0 | 126 | 228.0 | 0.4% |
| wanderer | 2x | 2000 | 6.3% | 4% | 62.0 | 120 | 140.0 | 6.3% |
| runner | 1x | 5145 | 0.0% | 0% | 88 | 132 | 225 | 0.0% |
| runner | 2x | 3561 | 0.3% | 0% | 80 | 124 | 140 | 0.3% |
| player | 1x | 18884 | 7.2% | 3% | 118 | 214 | 222.0 | 6.7% |
| player | 2x | 8424 | 25.4% | 4% | 116 | 188 | 137.0 | 25.3% |

## D. Upgrade value (player bot, 1x, start with the upgrade)

| Upgrade | Runs | Median | Mean | Delta vs none | 95% CI |
|---|---|---|---|---|---|
| wide | 2000 | 12.0 | 13.29 | +3.85 | ±0.37 |
| spread | 2000 | 10.0 | 12.43 | +2.99 | ±0.37 |
| remote | 2000 | 9.0 | 11.29 | +1.85 | ±0.35 |
| shield | 2000 | 9.0 | 10.99 | +1.55 | ±0.33 |
| heal | 2000 | 9.0 | 10.69 | +1.25 | ±0.32 |
| cluster | 2000 | 9.0 | 10.42 | +0.98 | ±0.28 |
| pierce | 2000 | 7.0 | 9.89 | +0.45 | ±0.33 |
| none | 2000 | 7.0 | 9.44 | -0.0 | ±0.31 |
| kick | 2000 | 7.0 | 9.44 | -0.0 | ±0.31 |
| torch | 2000 | 7.0 | 9.44 | -0.0 | ±0.31 |
| bombs | 2000 | 7.0 | 9.33 | -0.11 | ±0.29 |

## E. Floor modifiers (player bot)

**1x**

| Modifier | Floors | Death rate | Stuck rate | Turns | HP lost |
|---|---|---|---|---|---|
| brittle | 1880 | 8.8% | 1.0% | 127.4 | 0.34 |
| crowded | 1864 | 17.5% | 1.0% | 167.6 | 0.6 |
| dark | 1923 | 12.7% | 0.3% | 144.5 | 0.45 |
| none | 11349 | 9.2% | 0.6% | 145.1 | 0.39 |
| quiet | 1868 | 5.2% | 0.5% | 133.9 | 0.21 |

**2x**

| Modifier | Floors | Death rate | Stuck rate | Turns | HP lost |
|---|---|---|---|---|---|
| brittle | 403 | 25.6% | 1.7% | 130.7 | 0.68 |
| crowded | 357 | 37.3% | 2.2% | 159.9 | 0.93 |
| dark | 371 | 36.4% | 1.3% | 149.6 | 0.99 |
| none | 6959 | 20.7% | 1.3% | 147.5 | 0.73 |
| quiet | 334 | 21.9% | 1.5% | 149.4 | 0.67 |

## F. Floor generation

| Depth | Floors | Stairs unreachable | Items unreachable | Mean path | Max path | Soft blocks on path | Enemies 1x | Enemies 2x |
|---|---|---|---|---|---|---|---|---|
| 1 | 100000 | 0 | 0 | 90.3 | 248 | 3.66 | 2.0 | 4.0 |
| 3 | 100000 | 0 | 0 | 86.3 | 248 | 3.9 | 3.0 | 6.0 |
| 5 | 100000 | 0 | 0 | 86.2 | 248 | 3.9 | 4.13 | 7.75 |
| 8 | 100000 | 0 | 0 | 86.4 | 258 | 3.89 | 6.13 | 9.5 |
| 12 | 100000 | 0 | 0 | 86.2 | 248 | 3.89 | 7.75 | 9.75 |
| 16 | 100000 | 0 | 0 | 86.2 | 248 | 3.9 | 9.38 | 10.0 |
| 20 | 100000 | 0 | 0 | 86.1 | 266 | 3.89 | 9.5 | 10.0 |
| 30 | 100000 | 0 | 0 | 86.5 | 258 | 3.89 | 9.75 | 10.0 |

## G. Worst seeds (player bot died on floor 1-2)

| Seed | Mode | Depth | Turns | Killed by |
|---|---|---|---|---|
| 8AC9 | 1x | 1 | 66 | pacer |
| 915F | 1x | 1 | 66 | pacer |
| 718E | 1x | 1 | 92 | pacer |
| 35A6 | 1x | 1 | 92 | pacer |
| 5FB8 | 1x | 1 | 93 | pacer |
| A8BD | 1x | 1 | 97 | pacer |
| E709 | 1x | 1 | 108 | pacer |
| CE55 | 1x | 1 | 113 | pacer |
| DC29 | 1x | 1 | 115 | pacer |
| 568E | 1x | 1 | 122 | pacer |
| CF0C | 2x | 1 | 23 | pacer |
| 990C | 2x | 1 | 37 | pacer |
| AC20 | 2x | 1 | 38 | pacer |
| ADCD | 2x | 1 | 49 | pacer |
| 922E | 2x | 1 | 51 | pacer |
| EFF4 | 2x | 1 | 62 | pacer |
| 33E1 | 2x | 1 | 63 | pacer |
| 65F7 | 2x | 1 | 66 | pacer |
| 1242 | 2x | 1 | 69 | own_bomb |
| B7B7 | 2x | 1 | 76 | pacer |
