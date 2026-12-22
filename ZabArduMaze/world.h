// Game state and turn logic. Pure C++ so it can be tested on a desktop.
#pragma once
#include "config.h"
#include "maze.h"

// ---------------------------------------------------------------- bombs
#define BF_ACTIVE 0x01
#define BF_ENEMY  0x02   // dropped by a bomber, does not count toward the cap
#define BF_SMALL  0x04   // cluster extra, does not count toward the cap
#define BF_FRESH  0x08   // placed this turn, skips its first fuse tick
#define BF_QUEUED 0x10   // waiting to explode in the current chain

struct Bomb {
  uint8_t x, y, fuse, flags;
  uint8_t range, spread, pierce;
  uint8_t seq;   // placement order, for "detonate the oldest"
};

// ---------------------------------------------------------------- enemies
#define EF_HIT 0x01      // already hit by the current blast
#define EF_TOUGH 0x02    // one extra HP (deep floors past the enemy cap); drawn inverted

struct Enemy {
  uint8_t x, y, type, dir, hp, stun, timer, flags;
};

struct Item {
  uint8_t x, y, type;
};

struct Player {
  uint8_t x, y, hp, iframes, shield, facing, torch;
  uint8_t upg[U_COUNT];   // upgrade levels, index by Upgrade
};

struct Game {
  uint16_t runSeed;
  uint8_t depth;
  uint8_t difficulty;      // 0 free play, 1 normal, 2 hard
  uint16_t turns;          // turns spent on this floor
  uint16_t hunterAt;       // turn the hunter appears (0 = never)
  bool hunterSpawned;
  uint8_t lastHit;         // HitSource of the last damage (for stats)
  uint8_t bombSeq;
  FloorInfo floor;
  uint8_t trailX[TRAIL_LEN], trailY[TRAIL_LEN];
  uint8_t trailHead;       // index of the newest trail entry
};

extern Game game;
extern Player player;
extern Bomb bombs[MAX_BOMBS];
extern Enemy enemies[MAX_ENEMIES];
extern Item items[MAX_ITEMS];

uint8_t upgradeMax(uint8_t type);     // level cap of an Upgrade

// ---------------------------------------------------------------- world.cpp
void worldNewRun(uint16_t seed, uint8_t difficulty);
void worldNewFloor();                 // generates game.depth's floor
uint8_t worldPlayerAction(uint8_t action);
uint8_t lightRadius();
bool isVisible(uint8_t x, uint8_t y);
void damagePlayer(uint8_t source);   // source: EnemyType or HitSource
bool playerAt(uint8_t x, uint8_t y);
uint8_t itemAt(uint8_t x, uint8_t y);
// Floor with no bomb or enemy on it. Ignores the player.
bool walkable(int8_t x, int8_t y);
void applyUpgrade(uint8_t type);
// Trail age of a tile: 0 = newest, NONE = not on the trail.
uint8_t trailAge(uint8_t x, uint8_t y);
// True in the 30 turns before the hunter arrives (HUD warning).
bool hunterWarning();

// ---------------------------------------------------------------- bombs.cpp
void bombsClear();
void bombsNewTurn();                  // call before each player action
uint8_t bombAt(uint8_t x, uint8_t y);
uint8_t freeBombSlot();
uint8_t playerBombCount();            // counts toward the cap
uint8_t playerBombsOnMap();           // any bomb the player owns
bool placeBomb(uint8_t x, uint8_t y, uint8_t fuse, uint8_t flags,
               uint8_t range, uint8_t spread, uint8_t pierce);
uint8_t playerFuse();                 // fuse of a bomb the player drops now
bool placePlayerBomb();
void placeDrops();                    // put down heart drops from the last blast (enemies.cpp)
void remoteDetonate(bool oldestOnly);
void tickBombs();
// Slides a bomb up to maxDist tiles. Returns the distance moved.
uint8_t kickBomb(uint8_t i, uint8_t dir, uint8_t maxDist, bool passEnemies);
uint8_t minFuse();                    // smallest fuse on the map, NONE if no bombs
bool blastAt(uint8_t x, uint8_t y);   // tile hit by the most recent explosion

// ---------------------------------------------------------------- enemies.cpp
void enemiesClear();
uint8_t enemyAt(uint8_t x, uint8_t y);
uint8_t spawnEnemy(uint8_t type, uint8_t x, uint8_t y);
void hitEnemy(uint8_t i, uint8_t pierce);
void enemiesAct();
void spawnFloorEnemies();
void clearEnemyHits();
