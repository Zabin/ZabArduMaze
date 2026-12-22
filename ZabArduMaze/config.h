// Shared constants and types. Pure C++ (no Arduboy headers) so the game
// logic can also be compiled and tested on a desktop machine.
#pragma once
#include <stdint.h>

// Constant tables go in flash on the Arduboy, because RAM is the tighter
// budget. On a desktop they are plain arrays.
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#endif

#define MAP_W 31
#define MAP_H 31
#define CELLS_W 15
#define CELLS_H 15
#define NUM_CELLS (CELLS_W * CELLS_H)   // 225, fits in a uint8_t index

#define MAX_BOMBS   8
#define MAX_ENEMIES 12
#define MAX_SPAWN   10   // leave room for splitter children and the hunter
#define MAX_ITEMS   4
#define TRAIL_LEN   24
#define MAX_HP      3

// Player bomb fuse: turns the player has to get clear. The first
// WIDE_FUSE_FREE levels of Wide come with no extra fuse; each level after
// that adds a turn, so a long blast stays escapable (see "Upgrades" in the
// README). The test build overrides WIDE_FUSE_FREE to compare rules.
#define FUSE_BASE   3
#ifndef WIDE_FUSE_FREE
#define WIDE_FUSE_FREE 1
#endif
// Extra fuse turns for a level of Wide.
inline uint8_t wideFuseBonus(uint8_t wide) {
  return wide > WIDE_FUSE_FREE ? wide - WIDE_FUSE_FREE : 0;
}

#define NONE        0xFF   // "no such index", also used for positions off the map

// Tiles are 2 bits. Value 3 is free (it was water, removed with the Flooded
// modifier).
enum Tile : uint8_t { T_FLOOR = 0, T_HARD = 1, T_SOFT = 2 };

enum Dir : uint8_t { D_UP = 0, D_RIGHT = 1, D_DOWN = 2, D_LEFT = 3 };
extern const int8_t DX[4];
extern const int8_t DY[4];

enum Modifier : uint8_t { MOD_NONE = 0, MOD_DARK, MOD_BRITTLE, MOD_CROWDED, MOD_QUIET, MOD_COUNT };

// Upgrades. Index 0 is unused so an item type of 0 can mean "no item".
enum Upgrade : uint8_t {
  U_NONE = 0, U_CAP, U_WIDE, U_SPREAD, U_PIERCE, U_CLUSTER,
  U_REMOTE, U_KICK, U_HEAL, U_SHIELD, U_TORCH, U_COUNT
};

enum EnemyType : uint8_t {
  E_NONE = 0, E_PACER, E_WANDERER, E_STALKER, E_ARMORED,
  E_SPLITTER, E_KICKER, E_BOMBER, E_HUNTER, E_COUNT
};

// What last hurt the player (Game::lastHit): an EnemyType, or one of these.
enum HitSource : uint8_t { HIT_NONE = 0, HIT_OWN_BOMB = E_COUNT, HIT_ENEMY_BOMB };

// Player actions passed to worldPlayerAction().
enum Action : uint8_t { A_UP = 0, A_RIGHT, A_DOWN, A_LEFT, A_BOMB, A_B };

// Results of worldPlayerAction().
enum TurnResult : uint8_t { TURN_NONE = 0, TURN_DONE, TURN_DESCEND, TURN_DEAD };
