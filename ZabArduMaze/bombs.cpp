#include "world.h"
#include "feedback.h"
#include <string.h>

Bomb bombs[MAX_BOMBS];

// Explosion chain queue. Each bomb is queued at most once (BF_QUEUED), so
// the queue can never hold more than MAX_BOMBS entries.
static uint8_t queue[MAX_BOMBS];
static uint8_t queueLen;
static uint8_t blastSource;   // HitSource of the bomb now exploding

// The blast overlay reuses the generation scratch buffer (121 bytes needed).
#define blastBits scratch

void bombsClear() {
  memset(bombs, 0, sizeof(bombs));
  memset(blastBits, 0, sizeof(scratch));
  queueLen = 0;
}

uint8_t bombAt(uint8_t x, uint8_t y) {
  for (uint8_t i = 0; i < MAX_BOMBS; i++)
    if ((bombs[i].flags & BF_ACTIVE) && bombs[i].x == x && bombs[i].y == y) return i;
  return NONE;
}

uint8_t freeBombSlot() {
  for (uint8_t i = 0; i < MAX_BOMBS; i++)
    if (!(bombs[i].flags & BF_ACTIVE)) return i;
  return NONE;
}

uint8_t playerBombCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_BOMBS; i++)
    if ((bombs[i].flags & (BF_ACTIVE | BF_ENEMY | BF_SMALL)) == BF_ACTIVE) n++;
  return n;
}

uint8_t playerBombsOnMap() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_BOMBS; i++)
    if ((bombs[i].flags & (BF_ACTIVE | BF_ENEMY)) == BF_ACTIVE) n++;
  return n;
}

uint8_t minFuse() {
  uint8_t m = NONE;
  for (uint8_t i = 0; i < MAX_BOMBS; i++)
    if ((bombs[i].flags & BF_ACTIVE) && bombs[i].fuse < m) m = bombs[i].fuse;
  return m;
}

bool blastAt(uint8_t x, uint8_t y) {
  return bitsGet(blastBits, (uint16_t)y * MAP_W + x);
}

bool placeBomb(uint8_t x, uint8_t y, uint8_t fuse, uint8_t flags,
               uint8_t range, uint8_t spread, uint8_t pierce) {
  if (bombAt(x, y) != NONE) return false;
  uint8_t i = freeBombSlot();
  if (i == NONE) return false;
  Bomb& b = bombs[i];
  b.x = x;
  b.y = y;
  b.fuse = fuse;
  b.flags = flags | BF_ACTIVE | BF_FRESH;
  b.range = range;
  b.spread = spread;
  b.pierce = pierce;
  b.seq = game.bombSeq++;
  return true;
}

// Is this tile free for a sliding or cluster bomb?
static bool bombCanEnter(int8_t x, int8_t y, bool passEnemies) {
  if (!inMap(x, y) || getTile(x, y) == T_HARD || getTile(x, y) == T_SOFT) return false;
  if (bombAt(x, y) != NONE) return false;
  if (player.x == x && player.y == y) return false;
  if (!passEnemies && enemyAt(x, y) != NONE) return false;
  return true;
}

uint8_t playerFuse() {
  if (player.upg[U_REMOTE]) return 8;   // remote: the fuse is a fallback timer
  uint8_t w = player.upg[U_WIDE];
  return FUSE_BASE + (w > WIDE_FUSE_FREE ? w - WIDE_FUSE_FREE : 0);
}

bool placePlayerBomb() {
  if (playerBombCount() >= 1 + player.upg[U_CAP]) return false;
  uint8_t fuse = playerFuse();
  if (!placeBomb(player.x, player.y, fuse, 0,
                 1 + player.upg[U_WIDE], player.upg[U_SPREAD], player.upg[U_PIERCE]))
    return false;

  // Cluster: extra small bombs laid out in front of the player.
  if (player.upg[U_CLUSTER]) {
    uint8_t extras = player.upg[U_CLUSTER] >= 2 ? 3 : 2;
    int8_t x = player.x, y = player.y;
    for (uint8_t n = 0; n < extras; n++) {
      x += DX[player.facing];
      y += DY[player.facing];
      if (!bombCanEnter(x, y, false)) break;
      if (!placeBomb(x, y, fuse, BF_SMALL, 1, 0, 0)) break;
    }
  }
  return true;
}

uint8_t kickBomb(uint8_t i, uint8_t dir, uint8_t maxDist, bool passEnemies) {
  Bomb& b = bombs[i];
  uint8_t moved = 0;
  while (moved < maxDist) {
    int8_t nx = b.x + DX[dir], ny = b.y + DY[dir];
    if (!bombCanEnter(nx, ny, passEnemies)) break;
    b.x = nx;
    b.y = ny;
    moved++;
  }
  // A bomb never rests on top of an enemy: back up until it is clear.
  while (moved && enemyAt(b.x, b.y) != NONE) {
    b.x -= DX[dir];
    b.y -= DY[dir];
    moved--;
  }
  return moved;
}

// ---------------------------------------------------------------- explosions

static void queueBomb(uint8_t i) {
  Bomb& b = bombs[i];
  if (!(b.flags & BF_ACTIVE) || (b.flags & BF_QUEUED)) return;
  b.flags |= BF_QUEUED;
  queue[queueLen++] = i;
}

// Everything on one blasted tile takes the hit.
static void blastTile(uint8_t x, uint8_t y, uint8_t pierce) {
  bitsSet(blastBits, (uint16_t)y * MAP_W + x);
  uint8_t e = enemyAt(x, y);
  if (e != NONE) hitEnemy(e, pierce);
  if (player.x == x && player.y == y) damagePlayer(blastSource);
  uint8_t b = bombAt(x, y);
  if (b != NONE) queueBomb(b);
  uint8_t it = itemAt(x, y);
  if (it != NONE) items[it].type = U_NONE;
}

static void blastArm(uint8_t x0, uint8_t y0, int8_t dx, int8_t dy,
                     uint8_t range, uint8_t pierce) {
  int8_t x = x0, y = y0;
  bool passedHard = false;
  for (uint8_t s = 0; s < range; s++) {
    x += dx;
    y += dy;
    if (!inMap(x, y)) return;
    uint8_t t = getTile(x, y);
    if (t == T_HARD) {
      // Pierce level 2 passes through one inner hard wall without breaking it.
      if (pierce >= 2 && !passedHard && !isBorder(x, y)) {
        passedHard = true;
        continue;
      }
      return;
    }
    blastTile(x, y, pierce);
    if (t == T_SOFT) {
      setTile(x, y, T_FLOOR);
      if (!pierce) return;
    }
  }
}

static void explode(uint8_t i) {
  Bomb b = bombs[i];
  bombs[i].flags = 0;
  blastSource = (b.flags & BF_ENEMY) ? HIT_ENEMY_BOMB : HIT_OWN_BOMB;
  blastTile(b.x, b.y, b.pierce);
  for (uint8_t d = 0; d < 4; d++) blastArm(b.x, b.y, DX[d], DY[d], b.range, b.pierce);
  if (b.spread) {
    for (int8_t dy = -1; dy <= 1; dy += 2)
      for (int8_t dx = -1; dx <= 1; dx += 2) blastArm(b.x, b.y, dx, dy, b.spread, 0);
  }
}

// Two explosions in one turn (remote, then a fuse running out) share the
// overlay, so only the first one clears it.
static bool blastThisTurn;
void bombsNewTurn() { blastThisTurn = false; }

static void resolveExplosions() {
  if (!queueLen) return;
  if (!blastThisTurn) memset(blastBits, 0, sizeof(scratch));
  blastThisTurn = true;
  fbBlast();   // first, so that a hit on the player turns the LED red
  for (uint8_t qi = 0; qi < queueLen; qi++) explode(queue[qi]);
  queueLen = 0;
  placeDrops();
}

void tickBombs() {
  for (uint8_t i = 0; i < MAX_BOMBS; i++) {
    Bomb& b = bombs[i];
    if (!(b.flags & BF_ACTIVE)) continue;
    if (b.flags & BF_FRESH) {
      b.flags &= ~BF_FRESH;
      continue;
    }
    if (b.fuse) b.fuse--;
    if (!b.fuse) queueBomb(i);
  }
  resolveExplosions();
}

void remoteDetonate(bool oldestOnly) {
  uint8_t pick = NONE;
  for (uint8_t i = 0; i < MAX_BOMBS; i++) {
    if ((bombs[i].flags & (BF_ACTIVE | BF_ENEMY)) != BF_ACTIVE) continue;
    if (!oldestOnly) {
      queueBomb(i);
    } else if (pick == NONE || (uint8_t)(bombs[i].seq - bombs[pick].seq) > 127) {
      pick = i;   // older by wrap-around-safe comparison
    }
  }
  if (pick != NONE) queueBomb(pick);
  resolveExplosions();
}
