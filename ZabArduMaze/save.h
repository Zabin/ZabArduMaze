// EEPROM save: best depth per difficulty, total runs, last seed.
#pragma once
#include <stdint.h>

struct SaveData {
  uint8_t magic[2];
  uint8_t best[3];      // best depth for free play, 1x, 2x
  uint16_t runs;
  uint16_t lastSeed;
};

extern SaveData save;
void saveLoad();
void saveWrite();

// Suspended run: written at the start of every floor, so switching off and
// choosing CONTINUE later restarts that floor with the HP, shield, torch and
// upgrades you arrived with. Floors are rebuilt from the seed, so only the
// player's state is stored (19 bytes). Deleted on death and on quit, so
// there is still permadeath.
void runSaveWrite();              // from game and player, after worldNewFloor()
bool runSaveLoad();               // into game and player, then worldNewFloor()
void runSaveClear();
uint8_t runSaveDepth();           // 0 = no suspended run
uint8_t runSaveMode();
