#include "world.h"
#include "feedback.h"
#include <string.h>

Game game;
Player player;
Item items[MAX_ITEMS];

// Max level per upgrade. Level 2 on a flag-type upgrade is the duplicate bonus.
static const uint8_t UPGRADE_MAX[U_COUNT] PROGMEM = {
  0,   // U_NONE
  5,   // U_CAP: up to 6 bombs at once
  3,   // U_WIDE: range up to 4
  2,   // U_SPREAD: 2 = diagonal arms reach 2 tiles
  2,   // U_PIERCE: 2 = also passes through one hard wall
  2,   // U_CLUSTER: 1 = 3 bombs, 2 = 4 bombs
  2,   // U_REMOTE: 1 = detonate all, 2 = detonate the oldest one at a time
  2,   // U_KICK: 1 = slides 4 tiles, 2 = slides until blocked, over enemies
  0,   // U_HEAL: applied immediately, not stored
  3,   // U_SHIELD: charges
  0,   // U_TORCH: adds turns, stored in player.torch
};

uint8_t upgradeMax(uint8_t type) { return pgm_read_byte(&UPGRADE_MAX[type]); }

// ---------------------------------------------------------------- lookups

bool playerAt(uint8_t x, uint8_t y) { return player.x == x && player.y == y; }

uint8_t itemAt(uint8_t x, uint8_t y) {
  for (uint8_t i = 0; i < MAX_ITEMS; i++)
    if (items[i].type && items[i].x == x && items[i].y == y) return i;
  return NONE;
}

bool walkable(int8_t x, int8_t y) {
  return isFloor(x, y) && bombAt(x, y) == NONE && enemyAt(x, y) == NONE;
}

// ---------------------------------------------------------------- vision

uint8_t lightRadius() {
  uint8_t r = (game.floor.modifier == MOD_DARK) ? 2 : 4;
  if (player.torch) r += 2;
  return r;
}

bool isVisible(uint8_t x, uint8_t y) {
  uint8_t r = lightRadius();
  uint8_t dx = absDiff(x, player.x), dy = absDiff(y, player.y);
  if (dx > r || dy > r) return false;
  return dx * dx + dy * dy <= r * r + r;
}

static void updateVisibility() {
  uint8_t r = lightRadius();
  for (int8_t y = player.y - r; y <= player.y + r; y++)
    for (int8_t x = player.x - r; x <= player.x + r; x++)
      if (inMap(x, y) && isVisible(x, y)) setSeen(x, y);
}

// ---------------------------------------------------------------- trail

static void pushTrail() {
  game.trailHead = (game.trailHead + 1) % TRAIL_LEN;
  game.trailX[game.trailHead] = player.x;
  game.trailY[game.trailHead] = player.y;
}

uint8_t trailAge(uint8_t x, uint8_t y) {
  for (uint8_t age = 0; age < TRAIL_LEN; age++) {
    uint8_t i = (game.trailHead + TRAIL_LEN - age) % TRAIL_LEN;
    if (game.trailX[i] == x && game.trailY[i] == y) return age;
  }
  return NONE;
}

// ---------------------------------------------------------------- player

void damagePlayer(uint8_t source) {
  if (player.iframes || player.hp == 0) return;
  game.lastHit = source;
  if (player.shield) {
    player.shield--;
    player.iframes = 2;
    fbShield();
    return;
  }
  player.hp--;
  player.iframes = 3;
  fbHurt();
}

void applyUpgrade(uint8_t type) {
  switch (type) {
    case U_HEAL:
      // Heal one heart, or overheal to max + 1 when already full.
      if (player.hp < MAX_HP + 1) player.hp++;
      break;
    case U_TORCH:
      player.torch = (player.torch > 255 - 80) ? 255 : player.torch + 80;
      break;
    case U_SHIELD:
      // Each shield is one more charge, up to the cap.
      if (player.shield < upgradeMax(U_SHIELD)) player.shield++;
      break;
    default:
      if (player.upg[type] < upgradeMax(type)) player.upg[type]++;
      break;
  }
}

// Picks a free tile for an item: a dead end, not the start or the stairs.
static bool placeItem(uint8_t slot) {
  for (uint8_t tries = 0; tries < 60; tries++) {
    uint8_t x = 1 + 2 * rngRange(CELLS_W), y = 1 + 2 * rngRange(CELLS_H);
    if (!isFloor(x, y)) continue;
    if (x == game.floor.startX && y == game.floor.startY) continue;
    if (x == game.floor.stairsX && y == game.floor.stairsY) continue;
    if (itemAt(x, y) != NONE) continue;
    // Prefer dead ends; accept anything after many tries.
    if (tries < 40 && openNeighbours(x, y) != 1) continue;
    items[slot].x = x;
    items[slot].y = y;
    // All upgrades have equal weight, picked from the floor seed.
    items[slot].type = 1 + rngRange(U_COUNT - 1);
    return true;
  }
  return false;
}

// ---------------------------------------------------------------- run / floor

void worldNewRun(uint16_t seed, uint8_t difficulty) {
  memset(&game, 0, sizeof(game));
  memset(&player, 0, sizeof(player));
  game.runSeed = seed ? seed : 1;
  game.difficulty = difficulty;
  game.depth = 1;
  player.hp = MAX_HP;
  player.facing = D_DOWN;
}

void worldNewFloor() {
  // At 2X modifiers start a floor later, so they don't land on the same
  // floor as stalkers (depth 3).
  generateFloor(floorSeed(game.runSeed, game.depth), game.depth, game.floor,
                game.difficulty >= 2 ? 4 : 3);

  bombsClear();
  enemiesClear();
  memset(items, 0, sizeof(items));
  game.turns = 0;
  game.hunterSpawned = false;

  player.x = game.floor.startX;
  player.y = game.floor.startY;
  player.iframes = 0;
  for (uint8_t i = 0; i < TRAIL_LEN; i++) {
    game.trailX[i] = NONE;
    game.trailY[i] = NONE;
  }
  pushTrail();

  uint8_t itemCount = 1 + rngRange(2);
  for (uint8_t i = 0; i < itemCount; i++) placeItem(i);

  spawnFloorEnemies();

  // The hunter shows up if you dawdle. Never in free play. The timer is a
  // base plus time per cell of the way to the stairs (about 2 tiles), so a
  // long floor gives more time: 1X 120 + 3/cell, 2X 50 + 2.5/cell, and Quiet
  // floors halve the base. A median floor (43 cells) gives 249 and 157 turns.
  game.hunterAt = 0;
  if (game.difficulty) {
    uint16_t base = game.difficulty >= 2 ? 50 : 120;
    if (game.floor.modifier == MOD_QUIET) base /= 2;
    uint16_t perCell2 = game.difficulty >= 2 ? 5 : 6;   // turns per 2 cells
    game.hunterAt = base + (uint16_t)game.floor.stairsDist * perCell2 / 2;
  }

  updateVisibility();
}

// ---------------------------------------------------------------- turn

#define HUNTER_WARN 30   // turns of warning before the hunter arrives

bool hunterWarning() {
  return game.hunterAt && !game.hunterSpawned && game.turns + HUNTER_WARN >= game.hunterAt;
}

static bool occupied(uint8_t x, uint8_t y) { return enemyAt(x, y) != NONE || playerAt(x, y); }

// Once per turn: warns that the hunter is coming, and brings it in on time.
static void updateHunter() {
  if (game.hunterAt && game.turns + HUNTER_WARN == game.hunterAt) fbHunterSoon();
  if (game.hunterSpawned || !game.hunterAt || game.turns < game.hunterAt) return;
  // It comes in at the entrance, or up the stairs if the entrance is taken,
  // so camping on the entrance does not hold it off.
  uint8_t x = game.floor.startX, y = game.floor.startY;
  if (occupied(x, y)) {
    x = game.floor.stairsX;
    y = game.floor.stairsY;
    if (occupied(x, y)) return;
  }
  if (spawnEnemy(E_HUNTER, x, y) != NONE) {
    game.hunterSpawned = true;
    fbHunter();
  }
}

static void endTurn() {
  game.turns++;
  pushTrail();
  if (player.iframes) player.iframes--;
  if (player.torch) player.torch--;
  enemiesAct();
  updateHunter();
  tickBombs();
  updateVisibility();
}

static uint8_t movePlayer(uint8_t dir) {
  player.facing = dir;
  int8_t nx = player.x + DX[dir], ny = player.y + DY[dir];
  if (!isFloor(nx, ny)) return TURN_NONE;

  uint8_t e = enemyAt(nx, ny);
  if (e != NONE) {
    // Bumping into an enemy hurts you. It still costs a turn.
    damagePlayer(enemies[e].type);
    return TURN_DONE;
  }

  uint8_t b = bombAt(nx, ny);
  if (b != NONE) {
    if (!player.upg[U_KICK]) return TURN_NONE;
    bool strong = player.upg[U_KICK] >= 2;
    if (!kickBomb(b, dir, strong ? 30 : 4, strong)) return TURN_NONE;
    return TURN_DONE;   // the player stays put, the bomb slides
  }

  player.x = nx;
  player.y = ny;
  uint8_t it = itemAt(nx, ny);
  if (it != NONE) {
    applyUpgrade(items[it].type);
    fbPickup(items[it].type);
    items[it].type = U_NONE;
  }
  if (nx == game.floor.stairsX && ny == game.floor.stairsY) return TURN_DESCEND;
  return TURN_DONE;
}

uint8_t worldPlayerAction(uint8_t action) {
  if (player.hp == 0) return TURN_DEAD;
  clearEnemyHits();
  bombsNewTurn();

  uint8_t result = TURN_DONE;
  if (action <= A_LEFT) {
    result = movePlayer(action);
    if (result == TURN_NONE) return TURN_NONE;
    if (result == TURN_DESCEND) {
      fbStairs();
      return TURN_DESCEND;
    }
  } else if (action == A_BOMB) {
    if (!placePlayerBomb()) return TURN_NONE;
  } else if (action == A_B) {
    // With the remote upgrade, B detonates. Otherwise it waits a turn.
    if (player.upg[U_REMOTE] && playerBombsOnMap()) remoteDetonate(player.upg[U_REMOTE] >= 2);
  }

  endTurn();
  return player.hp == 0 ? TURN_DEAD : TURN_DONE;
}
