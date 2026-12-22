// Desktop tests for the maze generator and the turn logic.
// Build and run with:  make -C test
#include "../ZabArduMaze/world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

extern int fbBlasts, fbHurts, fbStairsCount, fbHunterSoons, fbHunters;

static int failures = 0;
#define CHECK(cond, ...)                                       \
  do {                                                         \
    if (!(cond)) {                                             \
      failures++;                                              \
      if (failures < 20) {                                     \
        printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond); \
        printf(__VA_ARGS__);                                   \
        printf("\n");                                          \
      }                                                        \
    }                                                          \
  } while (0)

static bool passable(uint8_t t) { return t != T_HARD; }   // soft counts: you can bomb it

// Tile-level BFS distance from (sx,sy) to (tx,ty), -1 if unreachable.
static int tileDistance(int sx, int sy, int tx, int ty) {
  std::vector<int> dist(MAP_W * MAP_H, -1);
  std::vector<int> q;
  q.push_back(sy * MAP_W + sx);
  dist[sy * MAP_W + sx] = 0;
  for (size_t h = 0; h < q.size(); h++) {
    int c = q[h], x = c % MAP_W, y = c / MAP_W;
    if (x == tx && y == ty) return dist[c];
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], ny = y + DY[d];
      if (!inMap(nx, ny) || !passable(getTile(nx, ny))) continue;
      int n = ny * MAP_W + nx;
      if (dist[n] >= 0) continue;
      dist[n] = dist[c] + 1;
      q.push_back(n);
    }
  }
  return -1;
}

static void testGeneration() {
  int minStairs = 1000;
  long totalStairs = 0;
  int mods[MOD_COUNT] = {0};
  const int N = 3000;
  for (int s = 0; s < N; s++) {
    uint16_t seed = floorSeed(0x1234 + s * 7, (s % 20) + 1);
    uint8_t depth = (s % 20) + 1;
    FloorInfo a, b;
    generateFloor(seed, depth, a);
    std::vector<uint8_t> first(mapData, mapData + sizeof(mapData));
    generateFloor(seed, depth, b);
    CHECK(memcmp(first.data(), mapData, sizeof(mapData)) == 0, "seed %u not deterministic", seed);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0, "seed %u floor info differs", seed);

    // Border is solid.
    for (int i = 0; i < MAP_W; i++) {
      CHECK(getTile(i, 0) == T_HARD && getTile(i, MAP_H - 1) == T_HARD, "border top/bottom seed %u", seed);
      CHECK(getTile(0, i) == T_HARD && getTile(MAP_W - 1, i) == T_HARD, "border left/right seed %u", seed);
    }
    CHECK(getTile(a.startX, a.startY) == T_FLOOR, "start not floor seed %u", seed);
    CHECK(getTile(a.stairsX, a.stairsY) == T_FLOOR, "stairs not floor seed %u", seed);
    CHECK(a.modifier <= MOD_QUIET, "bad modifier");
    if (depth < 3) CHECK(a.modifier == MOD_NONE, "modifier on early floor");
    mods[a.modifier]++;

    // No soft blocks next to the start.
    for (int y = 1; y < MAP_H - 1; y++)
      for (int x = 1; x < MAP_W - 1; x++)
        if (abs(x - a.startX) + abs(y - a.startY) <= 2)
          CHECK(getTile(x, y) != T_SOFT, "soft near start seed %u", seed);

    // Only floor, hard and soft tiles (value 3 is unused since water went).
    for (int y = 0; y < MAP_H; y++)
      for (int x = 0; x < MAP_W; x++)
        CHECK(getTile(x, y) <= T_SOFT, "unknown tile seed %u", seed);

    // Stairs reachable, and every cell centre reachable.
    int d = tileDistance(a.startX, a.startY, a.stairsX, a.stairsY);
    CHECK(d > 0, "stairs unreachable seed %u", seed);
    for (int cy = 0; cy < CELLS_H; cy++)
      for (int cx = 0; cx < CELLS_W; cx++)
        CHECK(tileDistance(a.startX, a.startY, cx * 2 + 1, cy * 2 + 1) >= 0,
              "cell %d,%d unreachable seed %u", cx, cy, seed);
    if (d > 0) {
      if (d < minStairs) minStairs = d;
      totalStairs += d;
    }
    if (s % 100 == 0) {}   // cell check is slow; fine for 3000 seeds
  }
  printf("generation: %d floors, stairs path min %d avg %ld tiles, modifiers none/dark/brittle/crowded/quiet = %d/%d/%d/%d/%d\n",
         N, minStairs, totalStairs / N, mods[0], mods[1], mods[2], mods[3], mods[4]);
  CHECK(minStairs >= 10, "stairs too close (%d)", minStairs);
}

static void printMap() {
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < MAP_W; x++) {
      char c = " #%~"[getTile(x, y)];
      if (x == game.floor.stairsX && y == game.floor.stairsY) c = '>';
      if (itemAt(x, y) != NONE) c = '?';
      if (enemyAt(x, y) != NONE) c = 'e';
      if (x == player.x && y == player.y) c = '@';
      putchar(c);
    }
    putchar('\n');
  }
}

// Clear a small open arena around the player to test bombs in isolation.
static void openArena() {
  enemiesClear();
  bombsClear();
  memset(items, 0, sizeof(items));
  for (int y = 1; y < MAP_H - 1; y++)
    for (int x = 1; x < MAP_W - 1; x++) setTile(x, y, T_FLOOR);
  player.x = 15;
  player.y = 15;
}

static void testBombs() {
  worldNewRun(42, 0);
  worldNewFloor();
  openArena();
  int hp = player.hp;

  // Place a bomb, stand still: it goes off after the placement turn + 3.
  setTile(16, 15, T_SOFT);
  CHECK(worldPlayerAction(A_BOMB) == TURN_DONE, "place");
  CHECK(bombAt(15, 15) != NONE, "bomb placed");
  CHECK(worldPlayerAction(A_BOMB) == TURN_NONE, "cap of 1 bomb");
  worldPlayerAction(A_B);
  worldPlayerAction(A_B);
  CHECK(bombAt(15, 15) != NONE, "bomb still ticking after 2 waits");
  worldPlayerAction(A_B);
  CHECK(bombAt(15, 15) == NONE, "bomb exploded on 3rd wait");
  CHECK(getTile(16, 15) == T_FLOOR, "soft block destroyed");
  CHECK(player.hp == hp - 1, "own blast costs 1 hp (hp %d)", player.hp);

  // Walking away 2 tiles in a line is enough to escape range 1.
  player.iframes = 0;
  hp = player.hp;
  worldPlayerAction(A_BOMB);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_B);
  CHECK(player.hp == hp, "escaped the blast");

  // Chain reaction: enemy bomb next to a player bomb.
  openArena();
  placeBomb(20, 20, 3, BF_ENEMY, 1, 0, 0);
  placeBomb(21, 20, 9, BF_ENEMY, 1, 0, 0);
  for (int i = 0; i < 4; i++) worldPlayerAction(A_B);
  CHECK(bombAt(20, 20) == NONE && bombAt(21, 20) == NONE, "chain reaction");

  // Enemy killed by a blast; armoured survives the first hit.
  openArena();
  uint8_t p = spawnEnemy(E_PACER, 20, 18);
  uint8_t a = spawnEnemy(E_ARMORED, 20, 22);
  enemies[p].dir = D_UP; enemies[a].dir = D_DOWN;
  enemies[p].stun = 9; enemies[a].stun = 9;   // hold them in place
  placeBomb(20, 20, 1, BF_ENEMY, 2, 0, 0);
  worldPlayerAction(A_B);
  worldPlayerAction(A_B);
  CHECK(enemies[p].type == E_NONE, "pacer killed");
  CHECK(enemies[a].type == E_ARMORED && enemies[a].hp == 1, "armored survives first blast");

  // Killed enemies drop hearts half the time, after the blast (so the
  // blast that killed them doesn't destroy the heart).
  {
    int drops = 0;
    for (int k = 0; k < 40; k++) {
      openArena();
      uint8_t v = spawnEnemy(E_PACER, 20, 19);
      enemies[v].stun = 9;
      placeBomb(20, 20, 1, BF_ENEMY, 1, 0, 0);
      worldPlayerAction(A_B);
      worldPlayerAction(A_B);
      CHECK(enemies[v].type == E_NONE, "pacer killed for drop");
      uint8_t it = itemAt(20, 19);
      if (it != NONE) { drops++; CHECK(items[it].type == U_HEAL, "drop is a heart"); }
    }
    CHECK(drops > 8 && drops < 32, "about half of kills drop a heart (%d of 40)", drops);
  }

  // Tough enemies take one more hit, then look normal.
  openArena();
  {
    uint8_t v = spawnEnemy(E_PACER, 20, 19);
    enemies[v].hp++;
    enemies[v].flags |= EF_TOUGH;
    enemies[v].stun = 9;
    placeBomb(20, 20, 1, BF_ENEMY, 1, 0, 0);
    worldPlayerAction(A_B);
    worldPlayerAction(A_B);
    CHECK(enemies[v].type == E_PACER && !(enemies[v].flags & EF_TOUGH), "tough pacer survives one blast");
  }

  // Pierce passes through soft blocks.
  openArena();
  player.upg[U_PIERCE] = 1;
  player.upg[U_WIDE] = 2;
  setTile(16, 15, T_SOFT);
  setTile(17, 15, T_SOFT);
  worldPlayerAction(A_BOMB);
  CHECK(playerFuse() == FUSE_BASE + 1, "second Wide adds a fuse turn");
  worldPlayerAction(A_UP);
  worldPlayerAction(A_UP);
  worldPlayerAction(A_B);
  worldPlayerAction(A_B);
  CHECK(getTile(16, 15) == T_FLOOR && getTile(17, 15) == T_FLOOR, "pierce breaks both soft blocks");
  player.upg[U_WIDE] = 1;
  CHECK(playerFuse() == FUSE_BASE, "first Wide keeps the base fuse");
  player.upg[U_WIDE] = 3;
  CHECK(playerFuse() == FUSE_BASE + 2, "third Wide adds two fuse turns");
  player.upg[U_PIERCE] = 0;
  player.upg[U_WIDE] = 0;

  // Remote: B detonates; level 2 detonates only the oldest.
  openArena();
  player.upg[U_REMOTE] = 2;
  player.upg[U_CAP] = 2;
  worldPlayerAction(A_BOMB);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_BOMB);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_B);
  CHECK(bombAt(15, 15) == NONE && bombAt(13, 15) != NONE, "remote 2 detonates oldest first");
  player.upg[U_REMOTE] = 1;
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_B);
  CHECK(playerBombsOnMap() == 0, "remote 1 detonates all");

  // A remote blast and a timed one in the same turn both show.
  openArena();
  player.upg[U_REMOTE] = 1;
  worldPlayerAction(A_BOMB);
  worldPlayerAction(A_LEFT);
  worldPlayerAction(A_LEFT);
  placeBomb(22, 22, 1, BF_ENEMY, 1, 0, 0);
  bombs[bombAt(22, 22)].flags &= ~BF_FRESH;
  worldPlayerAction(A_B);
  CHECK(playerBombsOnMap() == 0 && bombAt(22, 22) == NONE, "both bombs went off");
  CHECK(blastAt(15, 15) && blastAt(22, 22), "both blasts are drawn");

  // Kick slides a bomb.
  openArena();
  player.upg[U_KICK] = 1;
  player.upg[U_REMOTE] = 0;
  placeBomb(16, 15, 9, BF_ENEMY, 1, 0, 0);
  CHECK(worldPlayerAction(A_RIGHT) == TURN_DONE, "kick");
  CHECK(bombAt(20, 15) != NONE, "kicked 4 tiles");

  // Cluster lays extra bombs ahead.
  openArena();
  player.upg[U_KICK] = 0;
  player.upg[U_CLUSTER] = 2;
  player.facing = D_DOWN;
  worldPlayerAction(A_BOMB);
  CHECK(bombAt(15, 16) != NONE && bombAt(15, 18) != NONE && bombAt(15, 19) == NONE, "cluster 2 lays 3 extras");

  player.upg[U_CLUSTER] = 0;

  // Upgrade caps and duplicates.
  memset(player.upg, 0, sizeof(player.upg));
  for (int i = 0; i < 10; i++) applyUpgrade(U_REMOTE);
  CHECK(player.upg[U_REMOTE] == 2, "remote caps at 2");
  player.hp = MAX_HP;
  applyUpgrade(U_HEAL);
  applyUpgrade(U_HEAL);
  CHECK(player.hp == MAX_HP + 1, "overheal to max+1");
  printf("bombs: ok checks done\n");
}

// Distance map to the stairs (soft blocks count as passable).
static std::vector<int> stairsDist;
static void buildStairsDist() {
  stairsDist.assign(MAP_W * MAP_H, -1);
  std::vector<int> q(1, game.floor.stairsY * MAP_W + game.floor.stairsX);
  stairsDist[q[0]] = 0;
  for (size_t h = 0; h < q.size(); h++) {
    int c = q[h], x = c % MAP_W, y = c / MAP_W;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], ny = y + DY[d];
      if (!inMap(nx, ny) || getTile(nx, ny) == T_HARD) continue;
      int n = ny * MAP_W + nx;
      if (stairsDist[n] >= 0) continue;
      stairsDist[n] = stairsDist[c] + 1;
      q.push_back(n);
    }
  }
}

// A simple bot: follow the path to the stairs, bomb soft blocks in the way
// and back off down the path while the bomb burns.
static int retreat = 0;
static uint8_t botAction() {
  if (retreat > 0) {
    retreat--;
    if (retreat >= 2) {
      // Move up the distance gradient (away from the stairs) or sideways.
      int best = -1, bestD = -1;
      for (int d = 0; d < 4; d++) {
        int nx = player.x + DX[d], ny = player.y + DY[d];
        uint8_t t = getTile(nx, ny);
        if (t != T_FLOOR || bombAt(nx, ny) != NONE || enemyAt(nx, ny) != NONE) continue;
        int dd = stairsDist[ny * MAP_W + nx];
        if (dd > bestD) { bestD = dd; best = d; }
      }
      if (best >= 0) return best;
    }
    return A_B;
  }
  int best = -1, bestD = 1 << 30;
  for (int d = 0; d < 4; d++) {
    int nx = player.x + DX[d], ny = player.y + DY[d];
    int dd = stairsDist[ny * MAP_W + nx];
    if (dd >= 0 && dd < bestD) { bestD = dd; best = d; }
  }
  if (best < 0) return rand() % 4;
  int nx = player.x + DX[best], ny = player.y + DY[best];
  if (getTile(nx, ny) == T_SOFT) {
    retreat = 4;
    return A_BOMB;
  }
  if (bombAt(nx, ny) != NONE || rand() % 100 < 10) return rand() % 5 == 0 ? A_B : rand() % 4;
  return best;
}

// Random play over many runs: checks invariants every turn.
// The hunter is announced 30 turns early, then on arrival; never in free play.
static void testHunterWarning() {
  for (uint8_t diff = 0; diff <= 2; diff++) {
    worldNewRun(7, diff);
    worldNewFloor();
    enemiesClear();               // nothing else on the floor to interfere
    // At 1x step off the entrance; at 2x camp on it, so the hunter has to
    // come up the stairs instead.
    if (diff == 1)
      for (uint8_t d = A_UP; d <= A_LEFT; d++)
        if (worldPlayerAction(d) == TURN_DONE) break;
    fbHunterSoons = fbHunters = 0;
    uint16_t at = game.hunterAt;
    if (diff) {
      // Base plus time per cell to the stairs; Quiet halves the base.
      uint16_t base = diff >= 2 ? 50 : 120;
      if (game.floor.modifier == MOD_QUIET) base /= 2;
      CHECK(at == base + game.floor.stairsDist * (diff >= 2 ? 5 : 6) / 2,
            "diff %d: hunter timer %u for %d cells", diff, at, game.floor.stairsDist);
      CHECK(game.floor.stairsDist >= 5, "stairs distance %d", game.floor.stairsDist);
    }
    bool warnedEarly = false;
    for (uint16_t t = 0; t < 1000 && !game.hunterSpawned; t++) {
      worldPlayerAction(A_B);
      if (fbHunterSoons && !fbHunters && hunterWarning()) warnedEarly = true;
    }
    if (diff == 0) {
      CHECK(fbHunterSoons == 0 && fbHunters == 0 && !hunterWarning(), "free play: no hunter");
    } else {
      CHECK(fbHunterSoons == 1, "diff %d: one early warning (got %d)", diff, fbHunterSoons);
      CHECK(fbHunters == 1, "diff %d: one arrival (got %d)", diff, fbHunters);
      CHECK(warnedEarly, "diff %d: HUD warning before arrival", diff);
      CHECK(game.turns == at, "diff %d: arrives on turn %u (got %u)", diff, at, game.turns);
      CHECK(!hunterWarning(), "diff %d: HUD warning off after arrival", diff);
    }
  }
}

static void testRandomPlay() {
  srand(7);
  int deaths = 0, descents = 0, maxDepth = 0, turnsTotal = 0;
  int deathsBy[3] = {0}, depthBy[3] = {0};
  int enemiesSeen[3] = {0};
  for (int run = 0; run < 300; run++) {
    uint8_t diff = run % 3;
    worldNewRun(rand() & 0xFFFF, diff);
    worldNewFloor();
    buildStairsDist();
    retreat = 0;
    for (int t = 0; t < 4000; t++) {
      uint8_t act = (rand() % 100 < 3) ? (uint8_t)A_BOMB : botAction();
      if (rand() % 60 == 0) applyUpgrade(1 + rand() % (U_COUNT - 1));
      if (rand() % 40 == 0) buildStairsDist();   // soft blocks get destroyed

      uint8_t res = worldPlayerAction(act);
      turnsTotal++;
      CHECK(inMap(player.x, player.y), "player out of map");
      uint8_t pt = getTile(player.x, player.y);
      CHECK(pt == T_FLOOR, "player inside wall");
      int live = 0;
      for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& e = enemies[i];
        if (!e.type) continue;
        live++;
        CHECK(e.type < E_COUNT, "bad enemy type");
        CHECK(inMap(e.x, e.y) && !isBorder(e.x, e.y), "enemy out of map");
        if (e.type != E_HUNTER) {
          uint8_t et = getTile(e.x, e.y);
          CHECK(et == T_FLOOR, "enemy %d inside wall", e.type);
        }
        CHECK(!(e.x == player.x && e.y == player.y), "enemy on player");
      }
      if (diff == 0) CHECK(live == 0, "enemies in free play");
      enemiesSeen[diff] += live;
      for (int i = 0; i < MAX_BOMBS; i++)
        if (bombs[i].flags & BF_ACTIVE)
          CHECK(getTile(bombs[i].x, bombs[i].y) != T_HARD && getTile(bombs[i].x, bombs[i].y) != T_SOFT,
                "bomb in wall");
      CHECK(playerBombCount() <= 1 + player.upg[U_CAP], "over bomb cap");
      CHECK(player.hp <= MAX_HP + 1, "hp over max");

      if (res == TURN_DEAD) { deaths++; deathsBy[diff]++; break; }
      if (res == TURN_DESCEND) {
        descents++;
        game.depth++;
        if (game.depth > maxDepth) maxDepth = game.depth;
        if (game.depth > depthBy[diff]) depthBy[diff] = game.depth;
        if (game.depth > 40) break;
        worldNewFloor();
        buildStairsDist();
        retreat = 0;
      }
    }
  }
  printf("random play: %d turns, %d descents, %d deaths, max depth %d, avg live enemies free/1x/2x = %.2f/%.2f/%.2f\n",
         turnsTotal, descents, deaths, maxDepth,
         enemiesSeen[0] / (double)turnsTotal * 3, enemiesSeen[1] / (double)turnsTotal * 3,
         enemiesSeen[2] / (double)turnsTotal * 3);
  printf("  by difficulty free/1x/2x: deaths %d/%d/%d, max depth %d/%d/%d\n", deathsBy[0], deathsBy[1],
         deathsBy[2], depthBy[0], depthBy[1], depthBy[2]);
  CHECK(descents > 0, "never descended");
}

// Very deep floors: the enemy count and the share of tough enemies stay at
// their caps instead of wrapping around in 8 bits.
static void testDeepFloors() {
  for (int depth = 40; depth <= 255; depth += 43) {
    int live = 0, tough = 0, floors = 0;
    for (uint16_t s = 1; s <= 60; s++) {
      worldNewRun(s * 977, 2);
      game.depth = depth;
      worldNewFloor();
      if (game.floor.modifier == MOD_QUIET) continue;
      floors++;
      for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemies[i].type) { live++; if (enemies[i].flags & EF_TOUGH) tough++; }
    }
    CHECK(live >= floors * (MAX_SPAWN - 1), "depth %d: %d enemies on %d floors", depth, live, floors);
    CHECK(tough * 100 > live * 40, "depth %d: %d of %d tough", depth, tough, live);
  }
}

int main(int argc, char** argv) {
  if (argc > 1) {
    // ./host_test SEED DEPTH  prints a floor
    worldNewRun((uint16_t)strtoul(argv[1], 0, 0), 1);
    game.depth = argc > 2 ? atoi(argv[2]) : 1;
    worldNewFloor();
    printMap();
    printf("modifier %d\n", game.floor.modifier);
    return 0;
  }
  testGeneration();
  testBombs();
  testHunterWarning();
  testDeepFloors();
  testRandomPlay();
  printf("RAM for game state: map %zu + seen %zu + scratch %zu + bombs %zu + enemies %zu + items %zu + game %zu + player %zu = %zu bytes\n",
         sizeof(mapData), sizeof(seenBits), sizeof(scratch), sizeof(bombs), sizeof(enemies),
         sizeof(items), sizeof(game), sizeof(player),
         sizeof(mapData) + sizeof(seenBits) + sizeof(scratch) + sizeof(bombs) + sizeof(enemies) +
             sizeof(items) + sizeof(game) + sizeof(player));
  printf(failures ? "\n%d FAILURES\n" : "\nALL TESTS PASSED\n", failures);
  return failures ? 1 : 0;
}
