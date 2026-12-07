#include "maze.h"
#include <string.h>

const int8_t DX[4] = { 0, 1, 0, -1 };
const int8_t DY[4] = { -1, 0, 1, 0 };

uint8_t mapData[(MAP_W * MAP_H + 3) / 4];
uint8_t seenBits[(MAP_W * MAP_H + 7) / 8];
uint8_t scratch[240];

static uint16_t rngState = 1;

// ---------------------------------------------------------------- storage

uint8_t getTile(uint8_t x, uint8_t y) {
  uint16_t i = (uint16_t)y * MAP_W + x;
  return (mapData[i >> 2] >> ((i & 3) * 2)) & 3;
}

void setTile(uint8_t x, uint8_t y, uint8_t t) {
  uint16_t i = (uint16_t)y * MAP_W + x;
  uint8_t shift = (i & 3) * 2;
  mapData[i >> 2] = (mapData[i >> 2] & ~(3 << shift)) | ((t & 3) << shift);
}

bool inMap(int8_t x, int8_t y) {
  return x >= 0 && y >= 0 && x < MAP_W && y < MAP_H;
}

bool isBorder(uint8_t x, uint8_t y) {
  return x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1;
}

bool bitsGet(const uint8_t* bits, uint16_t i) { return bits[i >> 3] & (1 << (i & 7)); }
void bitsSet(uint8_t* bits, uint16_t i) { bits[i >> 3] |= (1 << (i & 7)); }

bool getSeen(uint8_t x, uint8_t y) { return bitsGet(seenBits, (uint16_t)y * MAP_W + x); }
void setSeen(uint8_t x, uint8_t y) { bitsSet(seenBits, (uint16_t)y * MAP_W + x); }

// ---------------------------------------------------------------- PRNG

void rngSeed(uint16_t s) { rngState = s ? s : 0xACE1; }

uint16_t rngNext() {
  // 16-bit xorshift (7, 9, 8): full period of 65535.
  rngState ^= rngState << 7;
  rngState ^= rngState >> 9;
  rngState ^= rngState << 8;
  return rngState;
}

uint8_t rngRange(uint8_t n) { return n ? rngNext() % n : 0; }

uint16_t floorSeed(uint16_t runSeed, uint8_t depth) {
  uint16_t s = runSeed + (uint16_t)depth * 40503u;
  return s ? s : 1;
}

// ---------------------------------------------------------------- helpers

static inline uint8_t cellX(uint8_t c) { return c % CELLS_W; }
static inline uint8_t cellY(uint8_t c) { return c / CELLS_W; }
static inline uint8_t tileOf(uint8_t cellCoord) { return cellCoord * 2 + 1; }

static bool isOpen(uint8_t t) { return t == T_FLOOR; }

uint8_t openNeighbours(uint8_t x, uint8_t y) {
  uint8_t n = 0;
  for (uint8_t d = 0; d < 4; d++) {
    int8_t nx = x + DX[d], ny = y + DY[d];
    if (inMap(nx, ny) && isOpen(getTile(nx, ny))) n++;
  }
  return n;
}

// Is the wall between this cell and its neighbour in direction d passable
// (floor or soft)? Used for the cell-level BFS.
static bool cellLinked(uint8_t cx, uint8_t cy, uint8_t d) {
  return getTile(tileOf(cx) + DX[d], tileOf(cy) + DY[d]) != T_HARD;
}

static bool cellInBounds(int8_t cx, int8_t cy) {
  return cx >= 0 && cy >= 0 && cx < CELLS_W && cy < CELLS_H;
}

// ---------------------------------------------------------------- steps

// Iterative recursive backtracker. Stack lives in scratch (max 225 entries),
// the visited set in seenBits (cleared again before play).
static void carve(uint8_t startCell) {
  memset(seenBits, 0, sizeof(seenBits));
  uint8_t sp = 0;
  scratch[sp++] = startCell;
  bitsSet(seenBits, startCell);
  setTile(tileOf(cellX(startCell)), tileOf(cellY(startCell)), T_FLOOR);

  while (sp) {
    uint8_t c = scratch[sp - 1];
    uint8_t cx = cellX(c), cy = cellY(c);
    uint8_t opts[4], n = 0;
    for (uint8_t d = 0; d < 4; d++) {
      int8_t nx = cx + DX[d], ny = cy + DY[d];
      if (cellInBounds(nx, ny) && !bitsGet(seenBits, ny * CELLS_W + nx)) opts[n++] = d;
    }
    if (!n) { sp--; continue; }
    uint8_t d = opts[rngRange(n)];
    uint8_t nx = cx + DX[d], ny = cy + DY[d];
    setTile(tileOf(cx) + DX[d], tileOf(cy) + DY[d], T_FLOOR);
    setTile(tileOf(nx), tileOf(ny), T_FLOOR);
    uint8_t nc = ny * CELLS_W + nx;
    bitsSet(seenBits, nc);
    scratch[sp++] = nc;
  }
}

// Open some dead ends into loops so there is always somewhere to run.
static void braid(uint8_t pct) {
  for (uint8_t c = 0; c < NUM_CELLS; c++) {
    uint8_t cx = cellX(c), cy = cellY(c);
    uint8_t tx = tileOf(cx), ty = tileOf(cy);
    if (openNeighbours(tx, ty) != 1 || rngRange(100) >= pct) continue;
    uint8_t opts[4], n = 0;
    for (uint8_t d = 0; d < 4; d++) {
      if (cellInBounds(cx + DX[d], cy + DY[d]) && getTile(tx + DX[d], ty + DY[d]) == T_HARD)
        opts[n++] = d;
    }
    if (n) {
      uint8_t d = opts[rngRange(n)];
      setTile(tx + DX[d], ty + DY[d], T_FLOOR);
    }
  }
}

// Carve a few open rooms (3x3 up to 5x5 tiles).
static void rooms() {
  uint8_t count = 2 + rngRange(3);
  for (uint8_t r = 0; r < count; r++) {
    uint8_t w = 2 + rngRange(2), h = 2 + rngRange(2);
    uint8_t rx = rngRange(CELLS_W - w + 1), ry = rngRange(CELLS_H - h + 1);
    for (uint8_t y = tileOf(ry); y <= tileOf(ry + h - 1); y++)
      for (uint8_t x = tileOf(rx); x <= tileOf(rx + w - 1); x++)
        setTile(x, y, T_FLOOR);
  }
}

static uint8_t manhattan(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by) {
  return (ax > bx ? ax - bx : bx - ax) + (ay > by ? ay - by : by - ay);
}

// Sprinkle breakable blocks. Soft blocks never trap the player: the player
// always has at least one bomb.
static void decorate(uint8_t mod, uint8_t sx, uint8_t sy) {
  uint8_t wallPct = (mod == MOD_BRITTLE) ? 35 : 10;
  uint8_t floorPct = (mod == MOD_BRITTLE) ? 15 : 6;
  for (uint8_t y = 1; y < MAP_H - 1; y++) {
    for (uint8_t x = 1; x < MAP_W - 1; x++) {
      uint8_t t = getTile(x, y);
      bool nearStart = manhattan(x, y, sx, sy) <= 2;
      bool between = (x & 1) != (y & 1);   // wall segment between two cells
      if (t == T_HARD && between && rngRange(100) < wallPct) {
        setTile(x, y, T_SOFT);
      } else if (t == T_FLOOR && !nearStart) {
        if (rngRange(100) < floorPct) setTile(x, y, T_SOFT);
      }
    }
  }
  // The start area must be clear so the first bomb can be escaped.
  for (uint8_t y = 1; y < MAP_H - 1; y++)
    for (uint8_t x = 1; x < MAP_W - 1; x++)
      if (manhattan(x, y, sx, sy) <= 2 && getTile(x, y) == T_SOFT) setTile(x, y, T_FLOOR);
}

// ---------------------------------------------------------------- sealed pockets

// The soft block being checked. Away from the entrance every other soft
// block counts as already broken: a player who reached the spot came in
// through one of them, so only the block in front of them is still in place.
// In the entrance area (floor reachable from the start without bombing) the
// player broke nothing yet, so every soft block counts (strict).
static uint8_t pocketX, pocketY;
static bool strict;
static bool openTile(uint8_t x, uint8_t y) {
  uint8_t t = getTile(x, y);
  return t == T_FLOOR || (!strict && t == T_SOFT && (x != pocketX || y != pocketY));
}

// Marks in seenBits the floor reachable from the start without bombing.
// BFS with a ring queue of tile indices in scratch (120 entries: a maze's
// frontier is far smaller; if it ever fills, the rest stays unmarked, which
// only makes the check less strict there).
static void markEntranceArea(uint8_t sx, uint8_t sy) {
  uint16_t* q = (uint16_t*)scratch;
  const uint8_t QN = sizeof(scratch) / 2;
  memset(seenBits, 0, sizeof(seenBits));
  uint8_t head = 0, len = 0;
  uint16_t s = (uint16_t)sy * MAP_W + sx;
  q[0] = s;
  len = 1;
  bitsSet(seenBits, s);
  while (len) {
    uint16_t i = q[head];
    head = (head + 1) % QN;
    len--;
    uint8_t x = i % MAP_W, y = i / MAP_W;
    for (uint8_t d = 0; d < 4; d++) {
      uint8_t nx = x + DX[d], ny = y + DY[d];
      uint16_t n = (uint16_t)ny * MAP_W + nx;
      if (getTile(nx, ny) != T_FLOOR || bitsGet(seenBits, n) || len == QN) continue;
      bitsSet(seenBits, n);
      q[(head + len) % QN] = n;
      len++;
    }
  }
}

// Is open tile (x, y) in the blast of a bomb at (tx, ty) with this range and
// spread (no pierce)? Follows blastArm() in bombs.cpp: an arm stops at the
// first closed tile, so every tile before the target must be open.
static bool inBlast(uint8_t tx, uint8_t ty, uint8_t x, uint8_t y, uint8_t range, uint8_t spread) {
  int8_t dx = x - tx, dy = y - ty;
  uint8_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  uint8_t len;
  if (!ax) len = ay;
  else if (!ay) len = ax;
  else if (ax == ay) { if (ax > spread) return false; len = ax; }
  else return false;
  if (len > ((ax && ay) ? spread : range)) return false;
  int8_t sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
  for (uint8_t k = 1; k < len; k++)
    if (!openTile(tx + k * sx, ty + k * sy)) return false;
  return true;
}

// Can a player who drops a bomb on (tx, ty) reach a tile outside its blast
// within `fuse` moves, over open tiles? BFS within a 11x11 window: visited
// bits in scratch[0..15], queue in scratch[16..] (each entry one byte, the
// offset from (tx, ty) in two nibbles). Exits at the first safe tile.
static bool canOutrun(uint8_t tx, uint8_t ty, uint8_t range, uint8_t spread, uint8_t fuse) {
  uint8_t* vis = scratch;
  uint8_t* q = scratch + 16;
  memset(vis, 0, 16);
  uint8_t head = 0, tail = 0, levelEnd, depth = 0;
  q[tail++] = 0x55;   // offset (0, 0), each nibble biased by 5
  bitsSet(vis, 5 * 11 + 5);
  levelEnd = tail;
  while (head < tail) {
    if (head == levelEnd) { depth++; levelEnd = tail; }
    uint8_t o = q[head++];
    uint8_t x = tx + (o >> 4) - 5, y = ty + (o & 15) - 5;
    if (!inBlast(tx, ty, x, y, range, spread)) return true;
    if (depth >= fuse) continue;
    for (uint8_t d = 0; d < 4; d++) {
      uint8_t ox = (o >> 4) + DX[d], oy = (o & 15) + DY[d];
      if (ox > 10 || oy > 10) continue;   // also catches 0 - 1 = 255
      uint8_t nx = tx + ox - 5, ny = ty + oy - 5;
      if (!inMap(nx, ny) || isBorder(nx, ny) || !openTile(nx, ny)) continue;
      if (bitsGet(vis, ox * 11 + oy)) continue;
      bitsSet(vis, ox * 11 + oy);
      q[tail++] = (ox << 4) | oy;
    }
  }
  return false;
}

// A soft block that can only be bombed from a spot where the blast can't be
// outrun (a short dead end it closes off) becomes floor. Checked for every
// Wide level with its fuse (playerFuse() in bombs.cpp) and full Spread, so it
// holds whatever upgrades the player has. Wide 0 is covered by Wide 1 (same
// fuse, smaller blast).
static void openSealedPockets(uint8_t sx, uint8_t sy) {
  for (uint8_t pass = 0; pass < 3; pass++) {
    bool changed = false;
    markEntranceArea(sx, sy);
    for (uint8_t y = 1; y < MAP_H - 1; y++)
      for (uint8_t x = 1; x < MAP_W - 1; x++) {
        if (getTile(x, y) != T_SOFT) continue;
        pocketX = x;
        pocketY = y;
        for (uint8_t d = 0; d < 4; d++) {
          uint8_t tx = x + DX[d], ty = y + DY[d];
          if (getTile(tx, ty) != T_FLOOR) continue;
          strict = bitsGet(seenBits, (uint16_t)ty * MAP_W + tx);
          bool ok = true;
          for (uint8_t w = 1; w <= 3 && ok; w++) {
            uint8_t fuse = FUSE_BASE + (w > WIDE_FUSE_FREE ? w - WIDE_FUSE_FREE : 0);
            ok = canOutrun(tx, ty, 1 + w, 2, fuse);
          }
          if (!ok) { setTile(x, y, T_FLOOR); changed = true; break; }
        }
      }
    if (!changed) break;
  }
}

// BFS over cells from the start, treating soft walls as passable. The last
// cell dequeued is the farthest one; dist gets its distance in cells. Queue
// in scratch, visited in seenBits.
static uint8_t farthestCell(uint8_t startCell, uint8_t& dist) {
  memset(seenBits, 0, sizeof(seenBits));
  uint8_t head = 0, tail = 0, levelEnd, level = 0;
  scratch[tail++] = startCell;
  bitsSet(seenBits, startCell);
  levelEnd = tail;
  uint8_t last = startCell;
  dist = 0;
  while (head < tail) {
    if (head == levelEnd) { level++; levelEnd = tail; }
    uint8_t c = scratch[head++];
    last = c;
    dist = level;
    uint8_t cx = cellX(c), cy = cellY(c);
    for (uint8_t d = 0; d < 4; d++) {
      int8_t nx = cx + DX[d], ny = cy + DY[d];
      if (!cellInBounds(nx, ny) || !cellLinked(cx, cy, d)) continue;
      uint8_t nc = ny * CELLS_W + nx;
      if (bitsGet(seenBits, nc)) continue;
      bitsSet(seenBits, nc);
      scratch[tail++] = nc;
    }
  }
  return last;
}

// ---------------------------------------------------------------- main

void generateFloor(uint16_t seed, uint8_t depth, FloorInfo& info, uint8_t firstModDepth) {
  rngSeed(seed);
  memset(mapData, 0x55, sizeof(mapData));   // 0b01 in every slot = all hard

  // Floor modifier: none on the first floors, then picked by the seed.
  uint8_t m = rngRange(8);
  info.modifier = MOD_NONE;
  if (depth >= firstModDepth && m >= 4) info.modifier = m - 3;   // 1..4, on half the floors

  uint8_t startCell = rngRange(NUM_CELLS);
  carve(startCell);
  braid(20);
  rooms();

  info.startX = tileOf(cellX(startCell));
  info.startY = tileOf(cellY(startCell));
  decorate(info.modifier, info.startX, info.startY);
  openSealedPockets(info.startX, info.startY);

  uint8_t far = farthestCell(startCell, info.stairsDist);
  info.stairsX = tileOf(cellX(far));
  info.stairsY = tileOf(cellY(far));
  setTile(info.stairsX, info.stairsY, T_FLOOR);

  memset(seenBits, 0, sizeof(seenBits));
  memset(scratch, 0, sizeof(scratch));
}
