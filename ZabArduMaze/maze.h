// Map storage, seeded PRNG and floor generation.
#pragma once
#include "config.h"

// 2 bits per tile: 31x31 tiles = 241 bytes.
extern uint8_t mapData[(MAP_W * MAP_H + 3) / 4];
// 1 bit per tile: which tiles the player has seen (fog of war memory).
extern uint8_t seenBits[(MAP_W * MAP_H + 7) / 8];
// Scratch buffer. During generation it holds the backtracker stack and the
// BFS queue. During play it holds the blast overlay bitmap.
extern uint8_t scratch[240];

uint8_t getTile(uint8_t x, uint8_t y);
void setTile(uint8_t x, uint8_t y, uint8_t t);
bool inMap(int8_t x, int8_t y);
bool isBorder(uint8_t x, uint8_t y);
bool isFloor(int8_t x, int8_t y);   // on the map, and neither wall nor soft block

uint8_t absDiff(uint8_t a, uint8_t b);
uint8_t distance(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by);   // in steps, ignoring walls

bool getSeen(uint8_t x, uint8_t y);
void setSeen(uint8_t x, uint8_t y);

// 1 bit per tile helpers over any bitmap of at least 121 bytes.
bool bitsGet(const uint8_t* bits, uint16_t i);
void bitsSet(uint8_t* bits, uint16_t i);

// Steps a 16-bit xorshift generator (7, 9, 8): full period of 65535. The
// state must not be 0. Shared by the map PRNG below and the effects one in
// feedback.cpp, which keep separate states.
uint16_t xorshift(uint16_t& state);

void rngSeed(uint16_t s);
uint16_t rngNext();
uint8_t rngRange(uint8_t n);   // 0 .. n-1

struct FloorInfo {
  uint8_t startX, startY;
  uint8_t stairsX, stairsY;
  uint8_t modifier;
  uint8_t stairsDist;   // cells from the start to the stairs (soft blocks count as open)
};

// Seed for a given floor of a run. Same run seed + depth = same floor.
uint16_t floorSeed(uint16_t runSeed, uint8_t depth);

// Builds the tiles for one floor. Leaves the PRNG seeded so the caller can
// keep drawing deterministic numbers (items, enemies) for the same floor.
// Modifiers start at firstModDepth.
void generateFloor(uint16_t seed, uint8_t depth, FloorInfo& info, uint8_t firstModDepth = 3);

// Number of open (non-hard, non-soft) orthogonal neighbours of a tile.
uint8_t openNeighbours(uint8_t x, uint8_t y);
