#include "world.h"
#include <string.h>

Enemy enemies[MAX_ENEMIES];

// First depth each type appears at 1x. At 2x the depth is halved.
static const uint8_t FIRST_DEPTH[E_COUNT] = { 0, 1, 3, 5, 7, 9, 11, 13, 0 };
static const uint8_t START_HP[E_COUNT]    = { 0, 1, 1, 1, 2, 1, 1, 1, 3 };
static uint8_t dropCount;   // heart drops waiting to be placed (below)

void enemiesClear() {
  memset(enemies, 0, sizeof(enemies));
  dropCount = 0;
}

void clearEnemyHits() {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) enemies[i].flags &= ~EF_HIT;
}

uint8_t enemyAt(uint8_t x, uint8_t y) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++)
    if (enemies[i].type && enemies[i].x == x && enemies[i].y == y) return i;
  return NONE;
}

uint8_t spawnEnemy(uint8_t type, uint8_t x, uint8_t y) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    if (enemies[i].type) continue;
    Enemy& e = enemies[i];
    memset(&e, 0, sizeof(e));
    e.type = type;
    e.x = x;
    e.y = y;
    e.hp = START_HP[type];
    e.dir = rngRange(4);
    return i;
  }
  return NONE;
}

// ---------------------------------------------------------------- heart drops

// A killed enemy drops a heart half the time (the hunter always). Drops are
// placed once the whole explosion has resolved, so the blast that made them
// can't also destroy them.
#define MAX_DROPS 4
static uint8_t dropX[MAX_DROPS], dropY[MAX_DROPS];

static void queueDrop(uint8_t type, uint8_t x, uint8_t y) {
  if (dropCount >= MAX_DROPS) return;
  if (type != E_HUNTER && rngRange(2)) return;
  dropX[dropCount] = x;
  dropY[dropCount] = y;
  dropCount++;
}

void placeDrops() {
  for (uint8_t d = 0; d < dropCount; d++) {
    if (itemAt(dropX[d], dropY[d]) != NONE) continue;
    for (uint8_t i = 0; i < MAX_ITEMS; i++) {
      if (items[i].type) continue;
      items[i].x = dropX[d];
      items[i].y = dropY[d];
      items[i].type = U_HEAL;
      break;
    }
  }
  dropCount = 0;
}

// ---------------------------------------------------------------- damage

void hitEnemy(uint8_t i, uint8_t pierce) {
  Enemy& e = enemies[i];
  if (!e.type || (e.flags & EF_HIT)) return;
  e.flags |= EF_HIT;
  if (pierce && e.type == E_ARMORED) e.hp = 0;   // pierce cracks armour outright
  else if (e.hp) e.hp--;

  if (e.hp) {
    e.flags &= ~EF_TOUGH;   // the extra HP is gone: drawn normally again
    e.stun = 2;   // survived: stunned for two turns
    return;
  }

  uint8_t type = e.type, x = e.x, y = e.y;
  e.type = E_NONE;
  queueDrop(type, x, y);
  if (type == E_SPLITTER) {
    // Two pacers: one in place, one on a free neighbouring tile. They are
    // marked as hit so the blast that made them does not also kill them.
    uint8_t a = spawnEnemy(E_PACER, x, y);
    if (a != NONE) enemies[a].flags |= EF_HIT;
    for (uint8_t d = 0; d < 4; d++) {
      int8_t nx = x + DX[d], ny = y + DY[d];
      if (!inMap(nx, ny) || getTile(nx, ny) == T_HARD || getTile(nx, ny) == T_SOFT) continue;
      if (enemyAt(nx, ny) != NONE || bombAt(nx, ny) != NONE) continue;
      if (player.x == nx && player.y == ny) continue;
      uint8_t b = spawnEnemy(E_PACER, nx, ny);
      if (b != NONE) enemies[b].flags |= EF_HIT;
      break;
    }
  }
}

// ---------------------------------------------------------------- movement

// Tile an ordinary enemy could stand on (ignores the player).
static bool walkable(int8_t x, int8_t y) {
  if (!inMap(x, y)) return false;
  uint8_t t = getTile(x, y);
  if (t == T_HARD || t == T_SOFT) return false;
  return bombAt(x, y) == NONE && enemyAt(x, y) == NONE;
}

// Moves or attacks in direction d. Returns true if the enemy used its turn.
static bool tryMove(Enemy& e, uint8_t d) {
  int8_t nx = e.x + DX[d], ny = e.y + DY[d];
  if (player.x == nx && player.y == ny) {
    damagePlayer(e.type);
    e.dir = d;
    return true;
  }
  if (!walkable(nx, ny)) return false;
  e.x = nx;
  e.y = ny;
  e.dir = d;
  return true;
}

// Pacer: keep going, turn at walls, reverse at dead ends and bombs.
static void pace(Enemy& e) {
  if (tryMove(e, e.dir)) return;
  uint8_t a = (e.dir + 1) & 3, b = (e.dir + 3) & 3;
  if (rngRange(2)) { uint8_t t = a; a = b; b = t; }
  if (tryMove(e, a) || tryMove(e, b)) return;
  tryMove(e, (e.dir + 2) & 3);
}

// Wanderer: like a pacer but picks a random way at junctions.
static void wander(Enemy& e) {
  uint8_t opts[4], n = 0;
  for (uint8_t d = 0; d < 4; d++)
    if (d != ((e.dir + 2) & 3) && walkable(e.x + DX[d], e.y + DY[d])) opts[n++] = d;
  if (n >= 2 && tryMove(e, opts[rngRange(n)])) return;
  pace(e);
}

static uint8_t dist(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by) {
  return (ax > bx ? ax - bx : bx - ax) + (ay > by ? ay - by : by - ay);
}

// Stalker: follows the freshest step of the player's scent trail nearby.
static void stalk(Enemy& e) {
  uint8_t best = NONE, bestAge = NONE;
  for (uint8_t d = 0; d < 4; d++) {
    int8_t nx = e.x + DX[d], ny = e.y + DY[d];
    if (player.x == nx && player.y == ny) { tryMove(e, d); return; }
    if (!walkable(nx, ny)) continue;
    uint8_t age = trailAge(nx, ny);
    if (age < bestAge) { bestAge = age; best = d; }
  }
  // Only step onto the trail if it is fresher than where we stand.
  if (best != NONE && bestAge < trailAge(e.x, e.y) && tryMove(e, best)) return;
  wander(e);
}

// Kicker: boots an adjacent bomb away from itself, otherwise wanders.
static void kicker(Enemy& e) {
  for (uint8_t d = 0; d < 4; d++) {
    uint8_t b = bombAt(e.x + DX[d], e.y + DY[d]);
    if (b != NONE && kickBomb(b, d, 4, false)) {
      e.dir = (d + 2) & 3;
      return;
    }
  }
  wander(e);
}

// Bomber: now and then drops a bomb and runs from it.
static void bomber(Enemy& e) {
  if (e.timer < 255) e.timer++;
  if (e.timer >= 8 && rngRange(3) == 0 && bombAt(e.x, e.y) == NONE &&
      dist(e.x, e.y, player.x, player.y) > 1) {
    if (placeBomb(e.x, e.y, 3, BF_ENEMY, 1, 0, 0)) {
      e.timer = 0;
      e.dir = (e.dir + 2) & 3;
    }
  }
  wander(e);
}

// Hunter: a slow wraith that drifts through walls straight at the player.
static void hunt(Enemy& e) {
  int8_t dx = (int8_t)player.x - e.x, dy = (int8_t)player.y - e.y;
  uint8_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
  uint8_t steps[2], n = 0;
  uint8_t h = dx > 0 ? D_RIGHT : D_LEFT, v = dy > 0 ? D_DOWN : D_UP;
  if (adx >= ady) { if (adx) steps[n++] = h; if (ady) steps[n++] = v; }
  else            { if (ady) steps[n++] = v; if (adx) steps[n++] = h; }
  for (uint8_t k = 0; k < n; k++) {
    uint8_t d = steps[k];
    int8_t nx = e.x + DX[d], ny = e.y + DY[d];
    if (player.x == nx && player.y == ny) { damagePlayer(E_HUNTER); return; }
    if (!inMap(nx, ny) || isBorder(nx, ny) || enemyAt(nx, ny) != NONE) continue;
    e.x = nx;
    e.y = ny;
    e.dir = d;
    return;
  }
}

// How many turns between moves for this type (1 = every turn).
static uint8_t moveEvery(uint8_t type) {
  bool hard = game.difficulty >= 2;
  if (type == E_ARMORED) return hard ? 1 : 2;
  if (type == E_HUNTER) return hard ? 2 : 3;
  return 1;
}

void enemiesAct() {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (!e.type) continue;
    if (e.stun) { e.stun--; continue; }
    if (game.turns % moveEvery(e.type)) continue;
    switch (e.type) {
      case E_PACER:    pace(e); break;
      case E_WANDERER: wander(e); break;
      case E_STALKER:  stalk(e); break;
      case E_ARMORED:  pace(e); break;
      case E_SPLITTER: wander(e); break;
      case E_KICKER:   kicker(e); break;
      case E_BOMBER:   bomber(e); break;
      case E_HUNTER:   hunt(e); break;
    }
  }
}

// ---------------------------------------------------------------- spawning

static bool unlocked(uint8_t type) {
  uint8_t first = FIRST_DEPTH[type];
  if (game.difficulty >= 2) first = (first + 1) / 2;
  return game.depth >= first;
}

void spawnFloorEnemies() {
  if (!game.difficulty) return;   // free play

  uint8_t count = (2 + game.depth / 2) * game.difficulty;
  if (game.floor.modifier == MOD_CROWDED) count += count / 2 + 1;
  if (game.floor.modifier == MOD_QUIET) count /= 2;
  if (count > MAX_SPAWN) count = MAX_SPAWN;

  // Past the cap the count stops growing, so enemies get tougher instead:
  // 5% more of them have an extra HP for every enemy over the cap the
  // depth would give (at most half). 1X from depth 18, 2X from depth 8.
  uint8_t raw = (2 + game.depth / 2) * game.difficulty;
  uint8_t toughPct = raw > MAX_SPAWN ? (raw - MAX_SPAWN) * 5 : 0;
  if (toughPct > 50) toughPct = 50;

  uint8_t pool[E_COUNT], poolLen = 0;
  for (uint8_t t = E_PACER; t < E_HUNTER; t++)
    if (unlocked(t)) pool[poolLen++] = t;

  uint8_t safe = game.difficulty >= 2 ? 7 : 10;
  for (uint8_t n = 0; n < count; n++) {
    for (uint8_t tries = 0; tries < 40; tries++) {
      uint8_t x = 1 + 2 * rngRange(CELLS_W), y = 1 + 2 * rngRange(CELLS_H);
      if (getTile(x, y) == T_HARD || getTile(x, y) == T_SOFT) continue;
      if (dist(x, y, game.floor.startX, game.floor.startY) < safe) continue;
      if (x == game.floor.stairsX && y == game.floor.stairsY) continue;
      if (enemyAt(x, y) != NONE || itemAt(x, y) != NONE) continue;
      // Crowded floors are mostly pacers.
      uint8_t type = (game.floor.modifier == MOD_CROWDED && rngRange(2))
                         ? (uint8_t)E_PACER : pool[rngRange(poolLen)];
      uint8_t i = spawnEnemy(type, x, y);
      if (i != NONE && toughPct && rngRange(100) < toughPct) {
        enemies[i].hp++;
        enemies[i].flags |= EF_TOUGH;
      }
      break;
    }
  }
}
