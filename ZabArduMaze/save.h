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
