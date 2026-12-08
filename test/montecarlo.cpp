// Monte Carlo playtesting: many seeded runs played by scripted bots, with
// per-run and per-floor stats written as CSV for tools/mc_report.py.
//
//   make -C test mc
//   test/mc --runs 5000 --diff 1 --bot player --out build/mc/x
//       writes build/mc/x.runs.csv and build/mc/x.floors.csv
//   test/mc --replay SEED --diff 1 --bot player     turn-by-turn trace
//   test/mc --gen 100000                            floor generation at scale
//   test/mc --escape 2000                           how escapable each blast shape is
//
// Bots play fair: no free upgrades, the same actions as a player, and a turn
// cap per floor so a stuck bot is counted instead of hidden.
//   wanderer  random legal moves and occasional bombs (a floor for comparison)
//   runner    shortest way to the stairs, bombs soft blocks in the way, keeps
//             out of blast lines using a danger map from fuses and ranges
//   player    runner + picks up nearby items, bombs enemies in line, keeps
//             away from enemies, and leaves before the hunter arrives
// By default bots see the whole map (optimistic). --fog limits them to tiles
// the player has seen and to bombs and enemies in the light.
#include "../ZabArduMaze/world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <random>
#include <string>
#include <vector>

// ---------------------------------------------------------------- options

enum Bot { BOT_WANDERER, BOT_RUNNER, BOT_PLAYER };

struct Options {
  int runs = 1000;
  uint32_t seed = 1;
  int diff = 1;
  Bot bot = BOT_PLAYER;
  bool fog = false;
  int startUpg = 0;      // apply this upgrade at the start of every run
  int startUpgN = 1;     // ... this many times (--start-upg wide:3)
  int floorCap = 1500;   // turns on one floor before the run counts as stuck
  int maxDepth = 60;     // stop a run here (counts as "maxdepth")
  int replay = -1;       // seed to trace
  long gen = 0;          // floors per depth for the generation check
  bool escape = false;   // --escape FLOORS: bomb escape check instead
  std::string out;
};
static Options opt;
static std::mt19937 rnd;

static const char* ACT_NAMES[] = {"up", "right", "down", "left", "bomb", "B"};
static const char* BOT_NAMES[] = {"wanderer", "runner", "player"};
static const char* UPG_NAMES[] = {"none", "bombs", "wide", "spread", "pierce", "cluster",
                                  "remote", "kick", "heal", "shield", "torch"};
static const char* MOD_NAMES[] = {"none", "dark", "brittle", "crowded", "quiet"};
static const char* HIT_NAMES[] = {"none", "pacer", "wanderer", "stalker", "armored", "splitter",
                                  "kicker", "bomber", "hunter", "own_bomb", "enemy_bomb"};

// ---------------------------------------------------------------- map helpers

static bool passable(int x, int y) {
  if (!inMap(x, y)) return false;
  uint8_t t = getTile(x, y);
  return t == T_FLOOR;
}

// What the bot knows. Without --fog it knows everything.
static bool knownTile(int x, int y) { return !opt.fog || getSeen(x, y); }
static bool seesNow(int x, int y) { return !opt.fog || isVisible(x, y); }

// Occupancy grids, rebuilt at the start of every decision (refreshGrids):
// bomb slot / known enemy slot per tile, or -1.
static int8_t bombGrid[MAP_H][MAP_W], enemyGrid[MAP_H][MAP_W];

static void refreshGrids() {
  memset(bombGrid, -1, sizeof(bombGrid));
  memset(enemyGrid, -1, sizeof(enemyGrid));
  for (int i = 0; i < MAX_BOMBS; i++)
    if (bombs[i].flags & BF_ACTIVE) bombGrid[bombs[i].y][bombs[i].x] = i;
  for (int i = 0; i < MAX_ENEMIES; i++)
    if (enemies[i].type && seesNow(enemies[i].x, enemies[i].y)) enemyGrid[enemies[i].y][enemies[i].x] = i;
}

static int enemyKnownAt(int x, int y) { return enemyGrid[y][x]; }
static bool bombOn(int x, int y) { return bombGrid[y][x] >= 0; }

// ---------------------------------------------------------------- danger map
// danger[y][x] = number of actions from now after which a blast hits the
// tile (1 = at the end of the next action), 255 = no known blast.

static uint8_t danger[MAP_H][MAP_W];

struct SimBomb {
  int x, y, t, range, spread, pierce;
  bool own;
};

// Tiles one bomb's blast covers, following blastArm() in bombs.cpp.
static void blastArm(std::vector<int>& out, int x, int y, int dx, int dy, int range, int pierce) {
  bool passedHard = false;
  for (int s = 0; s < range; s++) {
    x += dx;
    y += dy;
    if (!inMap(x, y)) return;
    uint8_t t = getTile(x, y);
    if (t == T_HARD) {
      if (pierce >= 2 && !passedHard && !isBorder(x, y)) { passedHard = true; continue; }
      return;
    }
    out.push_back(y * MAP_W + x);
    if (t == T_SOFT && !pierce) return;
  }
}

static void blastTiles(const SimBomb& b, std::vector<int>& out) {
  out.clear();
  out.push_back(b.y * MAP_W + b.x);
  for (int d = 0; d < 4; d++) blastArm(out, b.x, b.y, DX[d], DY[d], b.range, b.pierce);
  if (b.spread)
    for (int dy = -1; dy <= 1; dy += 2)
      for (int dx = -1; dx <= 1; dx += 2) blastArm(out, b.x, b.y, dx, dy, b.spread, 0);
}

static std::vector<SimBomb> knownBombs() {
  std::vector<SimBomb> v;
  for (int i = 0; i < MAX_BOMBS; i++) {
    const Bomb& b = bombs[i];
    if (!(b.flags & BF_ACTIVE)) continue;
    bool own = !(b.flags & BF_ENEMY);
    if (!own && !seesNow(b.x, b.y)) continue;
    int t = b.fuse + ((b.flags & BF_FRESH) ? 1 : 0);
    v.push_back({b.x, b.y, t < 1 ? 1 : t, b.range, b.spread, b.pierce, own});
  }
  return v;
}

// The bombs the player would add by pressing A now (main bomb + cluster).
static void hypotheticalBombs(std::vector<SimBomb>& v) {
  uint8_t fuse = playerFuse();
  v.push_back({player.x, player.y, 1 + fuse, 1 + player.upg[U_WIDE], player.upg[U_SPREAD],
               player.upg[U_PIERCE], true});
  if (player.upg[U_CLUSTER]) {
    int extras = player.upg[U_CLUSTER] >= 2 ? 3 : 2;
    int x = player.x, y = player.y;
    for (int n = 0; n < extras; n++) {
      x += DX[player.facing];
      y += DY[player.facing];
      if (!passable(x, y) || bombOn(x, y) ||
          enemyGrid[y][x] >= 0)
        break;
      v.push_back({x, y, 1 + fuse, 1, 0, 0, true});
    }
  }
}

static void buildDanger(std::vector<SimBomb> v) {
  memset(danger, 255, sizeof(danger));
  std::vector<std::vector<int>> tiles(v.size());
  for (size_t i = 0; i < v.size(); i++) blastTiles(v[i], tiles[i]);
  // Chains: a bomb in an earlier blast goes off with it.
  for (bool changed = true; changed;) {
    changed = false;
    for (size_t a = 0; a < v.size(); a++)
      for (int idx : tiles[a])
        for (size_t b = 0; b < v.size(); b++)
          if (v[b].y * MAP_W + v[b].x == idx && v[b].t > v[a].t) { v[b].t = v[a].t; changed = true; }
  }
  for (size_t a = 0; a < v.size(); a++)
    for (int idx : tiles[a]) {
      uint8_t& d = danger[idx / MAP_W][idx % MAP_W];
      if (v[a].t < d) d = v[a].t;
    }
}

static bool deadly(int x, int y, int k) { return danger[y][x] == k; }
static bool settled(int x, int y, int k) { return danger[y][x] == 255 || danger[y][x] < k; }

// Can the player, standing at (x, y) after k actions, reach a tile no
// future blast covers without being on a tile when it blows?
static bool canEscape(int x0, int y0, int k0) {
  static uint8_t seen[16][MAP_H][MAP_W];
  const int H = 12;
  memset(seen, 0, sizeof(seen));
  std::vector<int> cur{y0 * MAP_W + x0}, next;
  for (int k = k0; k < k0 + H; k++) {
    next.clear();
    for (int idx : cur) {
      int x = idx % MAP_W, y = idx / MAP_W;
      if (deadly(x, y, k)) continue;
      if (settled(x, y, k + 1)) return true;
      for (int d = -1; d < 4; d++) {
        int nx = d < 0 ? x : x + DX[d], ny = d < 0 ? y : y + DY[d];
        if (d >= 0 && (!passable(nx, ny) || bombOn(nx, ny) || enemyKnownAt(nx, ny) >= 0 ||
                       !knownTile(nx, ny)))
          continue;
        int s = (k - k0 + 1) & 15;
        if (seen[s][ny][nx]) continue;
        seen[s][ny][nx] = 1;
        next.push_back(ny * MAP_W + nx);
      }
    }
    cur.swap(next);
    if (cur.empty()) return false;
  }
  return !cur.empty();
}

// ---------------------------------------------------------------- distance field

static int dist[MAP_H][MAP_W];
// Consecutive turns the bot has waited; a long wait means it is boxed in.
static int waitStreak;
#define SOFT_COST 8   // a soft block costs a bomb cycle to get through

// Cost of stepping onto a tile, or -1 if it can never be entered.
static int tileCost(int x, int y, bool avoidEnemies) {
  if (!inMap(x, y) || isBorder(x, y)) return -1;
  int step;
  if (!knownTile(x, y)) step = 2;   // unexplored: assume open
  else if (passable(x, y)) step = 1;
  else if (getTile(x, y) == T_SOFT) step = SOFT_COST;
  else return -1;
  if (bombOn(x, y)) step += 4;
  if (avoidEnemies && enemyKnownAt(x, y) >= 0) step += 6;
  return step;
}

// Multi-source Dijkstra from the goal tiles: dist = cost of the cheapest way
// from a tile to a goal, paying each tile's cost on stepping onto it.
static int costGrid[MAP_H][MAP_W];

static void buildDist(const std::vector<int>& goals, bool avoidEnemies) {
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++) {
      dist[y][x] = 1 << 20;
      costGrid[y][x] = tileCost(x, y, avoidEnemies);
    }
  static std::vector<std::vector<int>> buckets;
  for (auto& b : buckets) b.clear();
  if (buckets.empty()) buckets.resize(1);
  for (int g : goals) { dist[g / MAP_W][g % MAP_W] = 0; buckets[0].push_back(g); }
  for (size_t c = 0; c < buckets.size(); c++) {
    for (size_t i = 0; i < buckets[c].size(); i++) {
      int idx = buckets[c][i], x = idx % MAP_W, y = idx / MAP_W;
      if (dist[y][x] != (int)c) continue;
      int step = costGrid[y][x];   // a neighbour steps onto (x, y)
      if (step < 0) continue;
      for (int d = 0; d < 4; d++) {
        int nx = x + DX[d], ny = y + DY[d];
        if (!inMap(nx, ny) || costGrid[ny][nx] < 0) continue;
        int nd = (int)c + step;
        if (nd >= dist[ny][nx]) continue;
        dist[ny][nx] = nd;
        if ((int)buckets.size() <= nd) buckets.resize(nd + 1);
        buckets[nd].push_back(ny * MAP_W + nx);
      }
    }
  }
}

// ---------------------------------------------------------------- bots

static bool stairsKnown() { return knownTile(game.floor.stairsX, game.floor.stairsY); }

// Does this enemy act after the player's next action? (enemiesAct() in
// enemies.cpp: stunned enemies skip, slow ones act every 2nd or 3rd turn.)
static bool actsNext(const Enemy& e) {
  if (e.stun) return false;
  bool hard = game.difficulty >= 2;
  int every = e.type == E_ARMORED ? (hard ? 1 : 2) : e.type == E_HUNTER ? (hard ? 2 : 3) : 1;
  return (game.turns + 1) % every == 0;
}

static int enemyRisk(int x, int y) {
  int r = 0;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || !seesNow(e.x, e.y)) continue;
    int d = abs(e.x - x) + abs(e.y - y);
    bool active = actsNext(e);
    if (e.type == E_HUNTER) {
      // The hunter's step is predictable (hunt() in enemies.cpp): it moves
      // along the longer axis toward the player, so only that tile is risky.
      if (!active) continue;
      int dx = x - e.x, dy = y - e.y;
      int tx = e.x, ty = e.y;
      if (abs(dx) >= abs(dy)) tx += dx > 0 ? 1 : dx < 0 ? -1 : 0;
      else ty += dy > 0 ? 1 : -1;
      if (tx == x && ty == y) r += 40;
      continue;
    }
    if (d <= 1 && active) r += 40;
    else if (d == 2 && active) r += 6;
  }
  return r;
}

// Walking distance from the nearest known enemy (the hunter walks through
// walls, so it counts in a straight line). Rebuilt once per decision.
static int enemyDist[MAP_H][MAP_W];

static void buildEnemyDist() {
  std::vector<int> q;
  for (int y = 0; y < MAP_H; y++)
    for (int x = 0; x < MAP_W; x++) enemyDist[y][x] = 1 << 20;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || !seesNow(e.x, e.y)) continue;
    if (e.type == E_HUNTER) {
      for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
          int d = abs(e.x - x) + abs(e.y - y);
          if (d < enemyDist[y][x]) enemyDist[y][x] = d;
        }
      continue;
    }
    enemyDist[e.y][e.x] = 0;
    q.push_back(e.y * MAP_W + e.x);
  }
  for (size_t i = 0; i < q.size(); i++) {
    int x = q[i] % MAP_W, y = q[i] / MAP_W;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], ny = y + DY[d];
      if (!passable(nx, ny) || enemyDist[ny][nx] <= enemyDist[y][x] + 1) continue;
      enemyDist[ny][nx] = enemyDist[y][x] + 1;
      q.push_back(ny * MAP_W + nx);
    }
  }
}

static int nearestEnemy(int x, int y) { return enemyDist[y][x]; }

static bool ownBombsOnMap() { return playerBombsOnMap() > 0; }

static bool canPlaceBomb() {
  return bombAt(player.x, player.y) == NONE &&
         playerBombCount() < 1 + player.upg[U_CAP];
}

// Is placing a bomb now survivable?
static bool bombIsSafe() {
  std::vector<SimBomb> v = knownBombs();
  hypotheticalBombs(v);
  buildDanger(v);
  bool ok = !deadly(player.x, player.y, 1) && canEscape(player.x, player.y, 1);
  return ok;
}

// Does the bomb we would place reach any known enemy?
static bool bombWouldHitEnemy() {
  std::vector<SimBomb> v;
  hypotheticalBombs(v);
  std::vector<int> tiles;
  for (auto& b : v) {
    blastTiles(b, tiles);
    for (int idx : tiles)
      if (enemyKnownAt(idx % MAP_W, idx / MAP_W) >= 0) return true;
  }
  return false;
}

// Remote detonation is safe if the player stands outside every own blast.
static bool detonateIsSafe() {
  std::vector<SimBomb> v = knownBombs();
  for (auto& b : v)
    if (b.own) b.t = 1;
  buildDanger(v);
  return !deadly(player.x, player.y, 1);
}

static uint8_t wandererAction() {
  int r = rnd() % 100;
  if (r < 6) return A_BOMB;
  if (r < 12) return A_B;
  return rnd() % 4;
}

static uint8_t smartAction(bool careful) {
  buildEnemyDist();
  // Remote: set off our bombs as soon as we are clear of them.
  if (player.upg[U_REMOTE] && ownBombsOnMap() && detonateIsSafe()) return A_B;

  // Goal: items nearby (careful bot, not when the hunter is due), else the
  // stairs, else (fog) the nearest unexplored tile.
  bool hunterDue = game.hunterAt && game.turns + 40 >= game.hunterAt;
  std::vector<int> goals;
  if (stairsKnown()) goals.push_back(game.floor.stairsY * MAP_W + game.floor.stairsX);
  else
    for (int y = 1; y < MAP_H - 1; y++)
      for (int x = 1; x < MAP_W - 1; x++)
        if (!getSeen(x, y)) goals.push_back(y * MAP_W + x);
  buildDist(goals, careful);
  if (careful && !hunterDue) {
    std::vector<int> itemGoals;
    for (int i = 0; i < MAX_ITEMS; i++)
      if (items[i].type && knownTile(items[i].x, items[i].y)) itemGoals.push_back(items[i].y * MAP_W + items[i].x);
    if (!itemGoals.empty()) {
      int save[MAP_H][MAP_W];
      memcpy(save, dist, sizeof(dist));
      buildDist(itemGoals, careful);
      if (dist[player.y][player.x] > 12) memcpy(dist, save, sizeof(dist));
    }
  }

  // Bomb: an enemy in the blast (careful bot), or a soft block is the next
  // step on the way.
  int here = dist[player.y][player.x];
  bool softNext = false;
  for (int d = 0; d < 4; d++) {
    int nx = player.x + DX[d], ny = player.y + DY[d];
    if (inMap(nx, ny) && getTile(nx, ny) == T_SOFT && knownTile(nx, ny) &&
        dist[ny][nx] + SOFT_COST <= here && !isBorder(nx, ny))
      softNext = true;
  }
  bool bestOpenIsWorse = true;
  for (int d = 0; d < 4; d++) {
    int nx = player.x + DX[d], ny = player.y + DY[d];
    if (passable(nx, ny) && !bombOn(nx, ny) && dist[ny][nx] < here) bestOpenIsWorse = false;
  }
  bool wantBomb = (softNext && bestOpenIsWorse) || (careful && !hunterDue && bombWouldHitEnemy());
  if (canPlaceBomb() && wantBomb && bombIsSafe()) return A_BOMB;
  // Cornered by an enemy next to us: trade a hit of our own to kill it.
  if (careful && canPlaceBomb() && nearestEnemy(player.x, player.y) <= 1 && bombWouldHitEnemy() &&
      player.hp + player.shield >= 2 && waitStreak >= 1)
    return A_BOMB;
  // Boxed in (e.g. a dead-end pocket and a long-range bomb): take the hit,
  // as a person would, if there is life to spare.
  if (canPlaceBomb() && softNext && bestOpenIsWorse && waitStreak >= 20 &&
      player.hp + player.shield >= 2)
    return A_BOMB;

  // Move or wait: the safest step that gets closest to the goal.
  buildDanger(knownBombs());
  bool waitDetonates = player.upg[U_REMOTE] && ownBombsOnMap();
  int bestScore = 1 << 30, best = -1;
  for (int a = -1; a < 4; a++) {
    int nx = player.x, ny = player.y;
    if (a >= 0) {
      nx += DX[a];
      ny += DY[a];
      if (!passable(nx, ny) || bombOn(nx, ny) || enemyGrid[ny][nx] >= 0) continue;
    } else if (waitDetonates) {
      continue;   // B would detonate; only allowed via detonateIsSafe above
    }
    int score = dist[ny][nx] * 10 + (rnd() % 3);
    if (careful) {
      score += enemyRisk(nx, ny) * 10;
      // Don't get cornered: avoid dead ends with an enemy close by.
      if (openNeighbours(nx, ny) <= 1 && nearestEnemy(nx, ny) <= 6 && dist[ny][nx] > 0) score += 300;
    }
    if (deadly(nx, ny, 1) || !canEscape(nx, ny, 1)) score += 1 << 24;
    if (score < bestScore) { bestScore = score; best = a; }
  }
  return best < 0 ? (uint8_t)A_B : (uint8_t)best;
}

static uint8_t botAction() {
  refreshGrids();
  uint8_t a;
  switch (opt.bot) {
    case BOT_WANDERER: a = wandererAction(); break;
    case BOT_RUNNER: a = smartAction(false); break;
    default: a = smartAction(true); break;
  }
  waitStreak = a == A_B ? waitStreak + 1 : 0;
  return a;
}

// ---------------------------------------------------------------- stats

struct FloorStats {
  int depth, modifier, turns, hpStart, hpEnd, shieldEnd;
  int hits[HIT_ENEMY_BOMB + 1];
  int itemsOffered, itemsPicked, kills, bombsPlaced;
  bool hunterSpawned;
  int hunterAt;
  const char* outcome;
};

struct RunStats {
  uint16_t seed;
  int depth, turns, kills, hunterSpawns;
  int picked[U_COUNT];
  const char* outcome;
  int diedBy;
};

static FILE* runsCsv;
static FILE* floorsCsv;

static void writeHeaders() {
  if (!runsCsv) return;
  fprintf(runsCsv, "seed,diff,bot,fog,start_upg,depth,outcome,died_by,turns,kills,hunter_spawns");
  for (int u = 1; u < U_COUNT; u++) fprintf(runsCsv, ",got_%s", UPG_NAMES[u]);
  fprintf(runsCsv, "\n");
  fprintf(floorsCsv, "seed,diff,bot,fog,start_upg,depth,modifier,outcome,turns,hp_start,hp_end,shield_end,"
                     "items_offered,items_picked,kills,bombs_placed,hunter_spawned,hunter_at");
  for (int h = 1; h <= HIT_ENEMY_BOMB; h++) fprintf(floorsCsv, ",hit_%s", HIT_NAMES[h]);
  fprintf(floorsCsv, "\n");
}

static void writeFloor(uint16_t seed, const FloorStats& f) {
  if (!floorsCsv) return;
  fprintf(floorsCsv, "%u,%d,%s,%d,%s,%d,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", seed, opt.diff,
          BOT_NAMES[opt.bot], opt.fog, UPG_NAMES[opt.startUpg], f.depth, MOD_NAMES[f.modifier],
          f.outcome, f.turns, f.hpStart, f.hpEnd, f.shieldEnd, f.itemsOffered, f.itemsPicked, f.kills,
          f.bombsPlaced, f.hunterSpawned, f.hunterAt);
  for (int h = 1; h <= HIT_ENEMY_BOMB; h++) fprintf(floorsCsv, ",%d", f.hits[h]);
  fprintf(floorsCsv, "\n");
}

static void writeRun(const RunStats& r) {
  if (!runsCsv) return;
  fprintf(runsCsv, "%u,%d,%s,%d,%s,%d,%s,%s,%d,%d,%d", r.seed, opt.diff, BOT_NAMES[opt.bot], opt.fog,
          UPG_NAMES[opt.startUpg], r.depth, r.outcome, r.diedBy ? HIT_NAMES[r.diedBy] : "",
          r.turns, r.kills, r.hunterSpawns);
  for (int u = 1; u < U_COUNT; u++) fprintf(runsCsv, ",%d", r.picked[u]);
  fprintf(runsCsv, "\n");
}

// ---------------------------------------------------------------- one run

static void printMap() {
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < MAP_W; x++) {
      char c = ".#%~"[getTile(x, y)];
      if (x == game.floor.stairsX && y == game.floor.stairsY) c = '>';
      if (itemAt(x, y) != NONE) c = '$';
      if (bombAt(x, y) != NONE) c = 'o';
      uint8_t e = enemyAt(x, y);
      if (e != NONE) c = '0' + enemies[e].type;
      if (x == player.x && y == player.y) c = '@';
      putchar(c);
    }
    putchar('\n');
  }
}

static int itemCount() {
  int n = 0;
  for (int i = 0; i < MAX_ITEMS; i++) n += items[i].type != 0;
  return n;
}

static RunStats playRun(uint16_t seed, bool trace) {
  RunStats r;
  memset(&r, 0, sizeof(r));
  r.seed = seed;
  rnd.seed(seed * 2654435761u + opt.bot);
  worldNewRun(seed, opt.diff);
  for (int n = 0; opt.startUpg && n < opt.startUpgN; n++) applyUpgrade(opt.startUpg);
  worldNewFloor();

  FloorStats f;
  auto startFloor = [&]() {
    memset(&f, 0, sizeof(f));
    f.depth = game.depth;
    f.modifier = game.floor.modifier;
    f.hunterAt = game.hunterAt;
    if (trace) printf("D%d start: stairs %d cells away, hunter at turn %d\n", game.depth,
                      game.floor.stairsDist, game.hunterAt);
    f.hpStart = player.hp;
    f.itemsOffered = itemCount();
    waitStreak = 0;
  };
  startFloor();

  for (;;) {
    // Snapshot for stats.
    uint8_t typesBefore[MAX_ENEMIES];
    for (int i = 0; i < MAX_ENEMIES; i++) typesBefore[i] = enemies[i].type;
    int lifeBefore = player.hp + player.shield;
    int bombsBefore = playerBombsOnMap();
    int itemsBefore = itemCount();

    uint8_t act = botAction();
    int itemHere = -1;
    if (act <= A_LEFT) {
      uint8_t it = itemAt(player.x + DX[act], player.y + DY[act]);
      if (it != NONE) itemHere = items[it].type;
    }
    uint8_t res = worldPlayerAction(act);
    if (res == TURN_NONE) { act = A_B; res = worldPlayerAction(A_B); }
    f.turns++;
    r.turns++;

    if (act == A_BOMB && playerBombsOnMap() > bombsBefore) f.bombsPlaced++;
    if (itemHere > 0 && itemCount() < itemsBefore) { f.itemsPicked++; r.picked[itemHere]++; }
    for (int i = 0; i < MAX_ENEMIES; i++)
      if (typesBefore[i] && enemies[i].type != typesBefore[i]) {
        f.kills++;
        r.kills++;
      }
    int lifeAfter = player.hp + player.shield;
    if (lifeAfter < lifeBefore && game.lastHit <= HIT_ENEMY_BOMB) f.hits[game.lastHit] += lifeBefore - lifeAfter;
    if (game.hunterSpawned) f.hunterSpawned = true;

    if (trace)
      printf("D%d T%d %s pos %d,%d hp %d sh %d bombs %d enemies %d%s\n", game.depth, game.turns,
             ACT_NAMES[act],
             player.x, player.y, player.hp, player.shield, playerBombsOnMap(),
             [] { int n = 0; for (auto& e : enemies) n += e.type != 0; return n; }(),
             lifeAfter < lifeBefore ? (std::string("  HIT by ") + HIT_NAMES[game.lastHit]).c_str() : "");

    auto endFloor = [&](const char* outcome) {
      f.outcome = outcome;
      f.hpEnd = player.hp;
      f.shieldEnd = player.shield;
      if (f.hunterSpawned) r.hunterSpawns++;
      writeFloor(seed, f);
    };

    if (res == TURN_DEAD) {
      endFloor("dead");
      r.outcome = "dead";
      r.diedBy = game.lastHit;
      if (trace) printMap();
      break;
    }
    if (res == TURN_DESCEND) {
      endFloor("descend");
      if (game.depth >= opt.maxDepth) { r.outcome = "maxdepth"; break; }
      game.depth++;
      worldNewFloor();
      startFloor();
      continue;
    }
    if (f.turns >= opt.floorCap) {
      endFloor("stuck");
      r.outcome = "stuck";
      if (trace) printMap();
      break;
    }
  }
  r.depth = game.depth;
  return r;
}

// ---------------------------------------------------------------- generation check

// 0-1 BFS from start: fewest soft blocks on a way to the stairs, and length.
static void genCheck() {
  static const int DEPTHS[] = {1, 3, 5, 8, 12, 16, 20, 30};
  printf("depth,floors,stairs_unreachable,items_unreachable,mean_path,max_path,mean_soft_on_path,"
         "mean_items,mean_enemies_1x,mean_enemies_2x,start_enemy_too_close\n");
  for (int depth : DEPTHS) {
    long unreachable = 0, itemsUnreach = 0, tooClose = 0;
    double sumPath = 0, sumSoft = 0, sumItems = 0, sumE[3] = {0, 0, 0};
    int maxPath = 0;
    for (long n = 0; n < opt.gen; n++) {
      uint16_t seed = (uint16_t)(1 + (n * 40503u + depth * 977u) % 65535);
      for (int diff = 1; diff <= 2; diff++) {
        worldNewRun(seed, diff);
        game.depth = depth;
        worldNewFloor();
        int ne = 0;
        for (auto& e : enemies)
          if (e.type) {
            ne++;
            int d = abs(e.x - game.floor.startX) + abs(e.y - game.floor.startY);
            if (d < (diff >= 2 ? 7 : 10)) tooClose++;
          }
        sumE[diff] += ne;
        if (diff == 2) continue;

        // Soft count (cost) and steps via 0-1 BFS (lexicographic: soft, steps).
        static int soft[MAP_H][MAP_W], steps[MAP_H][MAP_W];
        for (int y = 0; y < MAP_H; y++)
          for (int x = 0; x < MAP_W; x++) soft[y][x] = steps[y][x] = 1 << 20;
        std::vector<int> dq(MAP_W * MAP_H * 4);
        size_t head = MAP_W * MAP_H * 2, tail = head;
        int s0 = game.floor.startY * MAP_W + game.floor.startX;
        soft[game.floor.startY][game.floor.startX] = steps[game.floor.startY][game.floor.startX] = 0;
        dq[tail++] = s0;
        while (head < tail) {
          int idx = dq[head++], x = idx % MAP_W, y = idx / MAP_W;
          for (int d = 0; d < 4; d++) {
            int nx = x + DX[d], ny = y + DY[d];
            if (!inMap(nx, ny)) continue;
            uint8_t t = getTile(nx, ny);
            if (t == T_HARD) continue;
            int w = t == T_SOFT;
            int ns = soft[y][x] + w, nst = steps[y][x] + 1;
            if (ns < soft[ny][nx] || (ns == soft[ny][nx] && nst < steps[ny][nx])) {
              soft[ny][nx] = ns;
              steps[ny][nx] = nst;
              if (w) dq[tail++] = ny * MAP_W + nx;
              else dq[--head] = ny * MAP_W + nx;
            }
          }
        }
        int sx = game.floor.stairsX, sy = game.floor.stairsY;
        if (soft[sy][sx] >= (1 << 20)) { unreachable++; continue; }
        sumPath += steps[sy][sx];
        if (steps[sy][sx] > maxPath) maxPath = steps[sy][sx];
        sumSoft += soft[sy][sx];
        for (auto& it : items)
          if (it.type) {
            sumItems++;
            if (soft[it.y][it.x] >= (1 << 20)) itemsUnreach++;
          }
      }
    }
    double n = (double)opt.gen;
    printf("%d,%ld,%ld,%ld,%.1f,%d,%.2f,%.2f,%.2f,%.2f,%ld\n", depth, opt.gen, unreachable, itemsUnreach,
           sumPath / n, maxPath, sumSoft / n, sumItems / n, sumE[1] / n, sumE[2] / n, tooClose);
  }
}

// ---------------------------------------------------------------- main

// ---------------------------------------------------------------- escape check

// How safe is a bomb with a given blast? For every floor tile of many
// generated floors (no enemies, no other bombs), drop a bomb there and count
// the fewest moves to a tile outside its blast. With fuse F the player has F
// moves (the turn of the drop skips its tick), so the drop is survivable
// with no enemy in the way only if moves <= F. Also counts the tiles the
// blast covers (reach for hitting enemies).
struct BlastCfg { const char* name; int range, spread, pierce; };

static void escapeCheck() {
  const BlastCfg cfgs[] = {
      {"basic", 1, 0, 0},  {"wide1", 2, 0, 0},   {"wide2", 3, 0, 0},  {"wide3", 4, 0, 0},
      {"spread1", 1, 1, 0}, {"spread2", 1, 2, 0}, {"wide1_spread1", 2, 1, 0},
      {"pierce1", 1, 0, 1}, {"pierce2", 1, 0, 2}, {"wide1_pierce1", 2, 0, 1},
      {"wide2_pierce1", 3, 0, 1}};
  const int depths[] = {1, 4, 8};
  const int MAXM = 10;
  printf("config,depth,drops,cover_mean,m1,m2,m3,m4,m5,m6plus,never\n");
  for (int depth : depths) {
    for (const BlastCfg& c : cfgs) {
      long hist[MAXM + 2] = {0};
      long drops = 0, cover = 0;
      for (long f = 0; f < opt.gen; f++) {
        FloorInfo info;
        generateFloor(floorSeed((uint16_t)(1 + f * 7919u % 65535), depth), depth, info);
        for (int y = 1; y < MAP_H - 1; y++)
          for (int x = 1; x < MAP_W - 1; x++) {
            if (getTile(x, y) != T_FLOOR) continue;
            SimBomb b{x, y, 1, c.range, c.spread, c.pierce, true};
            std::vector<int> tiles;
            blastTiles(b, tiles);
            static uint8_t blast[MAP_H][MAP_W];
            memset(blast, 0, sizeof(blast));
            for (int idx : tiles) blast[idx / MAP_W][idx % MAP_W] = 1;
            cover += tiles.size();
            drops++;
            // BFS from the drop tile; the bomb tile can't be re-entered.
            static int d[MAP_H][MAP_W];
            for (auto& row : d) for (int& v : row) v = -1;
            std::vector<int> q{y * MAP_W + x};
            d[y][x] = 0;
            int m = -1;
            for (size_t h = 0; h < q.size() && m < 0; h++) {
              int cx = q[h] % MAP_W, cy = q[h] / MAP_W;
              if (!blast[cy][cx]) { m = d[cy][cx]; break; }
              if (d[cy][cx] >= MAXM) continue;
              for (int dd = 0; dd < 4; dd++) {
                int nx = cx + DX[dd], ny = cy + DY[dd];
                if (!passable(nx, ny) || d[ny][nx] >= 0) continue;
                d[ny][nx] = d[cy][cx] + 1;
                q.push_back(ny * MAP_W + nx);
              }
            }
            hist[m < 0 ? MAXM + 1 : m]++;
          }
      }
      long six = 0;
      for (int i = 6; i <= MAXM; i++) six += hist[i];
      printf("%s,%d,%ld,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", c.name, depth, drops,
             (double)cover / drops, (double)hist[1] / drops, (double)hist[2] / drops,
             (double)hist[3] / drops, (double)hist[4] / drops, (double)hist[5] / drops,
             (double)six / drops, (double)hist[MAXM + 1] / drops);
    }
  }
}

static int parseUpgrade(const char* s) {
  for (int u = 0; u < U_COUNT; u++)
    if (!strcmp(s, UPG_NAMES[u])) return u;
  fprintf(stderr, "unknown upgrade %s\n", s);
  exit(2);
}

int main(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() -> const char* {
      if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); }
      return argv[++i];
    };
    if (a == "--runs") opt.runs = atoi(next());
    else if (a == "--seed") opt.seed = strtoul(next(), 0, 0);
    else if (a == "--diff") opt.diff = atoi(next());
    else if (a == "--bot") {
      std::string b = next();
      opt.bot = b == "wanderer" ? BOT_WANDERER : b == "runner" ? BOT_RUNNER : BOT_PLAYER;
    } else if (a == "--fog") opt.fog = true;
    else if (a == "--start-upg") {
      std::string v = next();
      size_t c = v.find(':');
      if (c != std::string::npos) { opt.startUpgN = atoi(v.c_str() + c + 1); v.resize(c); }
      opt.startUpg = parseUpgrade(v.c_str());
    }
    else if (a == "--floor-cap") opt.floorCap = atoi(next());
    else if (a == "--max-depth") opt.maxDepth = atoi(next());
    else if (a == "--replay") opt.replay = strtoul(next(), 0, 0);
    else if (a == "--gen") opt.gen = atol(next());
    else if (a == "--escape") { opt.gen = atol(next()); opt.escape = true; }
    else if (a == "--out") opt.out = next();
    else {
      fprintf(stderr, "usage: mc [--runs N] [--seed S] [--diff 0|1|2] [--bot wanderer|runner|player]\n"
                      "          [--fog] [--start-upg NAME] [--floor-cap N] [--max-depth N]\n"
                      "          [--out PREFIX] | --replay SEED | --gen FLOORS | --escape FLOORS\n");
      return 2;
    }
  }

  if (opt.escape) { escapeCheck(); return 0; }
  if (opt.gen) { genCheck(); return 0; }
  if (opt.replay >= 0) {
    RunStats r = playRun((uint16_t)opt.replay, true);
    printf("seed %u: %s at depth %d after %d turns%s%s\n", r.seed, r.outcome, r.depth, r.turns,
           r.diedBy ? ", killed by " : "", r.diedBy ? HIT_NAMES[r.diedBy] : "");
    return 0;
  }

  if (!opt.out.empty()) {
    runsCsv = fopen((opt.out + ".runs.csv").c_str(), "w");
    floorsCsv = fopen((opt.out + ".floors.csv").c_str(), "w");
    if (!runsCsv || !floorsCsv) { perror(opt.out.c_str()); return 2; }
    writeHeaders();
  }

  // Run seeds: a fixed spread over the 16-bit seed space.
  std::vector<int> depths;
  int dead = 0, stuck = 0;
  long turns = 0;
  for (int i = 0; i < opt.runs; i++) {
    uint16_t seed = (uint16_t)(1 + (opt.seed * 7919u + i * 40503u) % 65535);
    RunStats r = playRun(seed, false);
    writeRun(r);
    depths.push_back(r.depth);
    dead += !strcmp(r.outcome, "dead");
    stuck += !strcmp(r.outcome, "stuck");
    turns += r.turns;
  }
  std::sort(depths.begin(), depths.end());
  printf("%s %dx%s%s%s: %d runs, median depth %d, p90 %d, max %d, dead %d, stuck %d, %ld turns\n",
         BOT_NAMES[opt.bot], opt.diff, opt.fog ? " fog" : "", opt.startUpg ? " +" : "",
         opt.startUpg ? UPG_NAMES[opt.startUpg] : "", opt.runs, depths[depths.size() / 2],
         depths[depths.size() * 9 / 10], depths.back(), dead, stuck, turns);
  if (runsCsv) { fclose(runsCsv); fclose(floorsCsv); }
  return 0;
}
