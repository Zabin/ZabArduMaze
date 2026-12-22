#include <Arduboy2.h>
#include <EEPROM.h>
#include <stddef.h>
#include "save.h"
#include "world.h"

// Offset past the area Arduboy2 reserves for system settings.
#define SAVE_ADDR (EEPROM_STORAGE_SPACE_START + 0x1A0)

SaveData save;

void saveLoad() {
  EEPROM.get(SAVE_ADDR, save);
  if (save.magic[0] != 'Z' || save.magic[1] != 'M') {
    memset(&save, 0, sizeof(save));
    save.magic[0] = 'Z';
    save.magic[1] = 'M';
    saveWrite();
  }
}

// EEPROM.put only writes bytes that changed, which saves EEPROM wear.
void saveWrite() { EEPROM.put(SAVE_ADDR, save); }

#define RUN_ADDR (SAVE_ADDR + 16)
#define RUN_MAGIC 'R'

struct RunSave {
  uint8_t magic;
  uint16_t seed;
  uint8_t difficulty, depth, hp, shield, torch;
  uint8_t upg[U_COUNT];
};

void runSaveWrite() {
  RunSave r;
  r.magic = RUN_MAGIC;
  r.seed = game.runSeed;
  r.difficulty = game.difficulty;
  r.depth = game.depth;
  r.hp = player.hp;
  r.shield = player.shield;
  r.torch = player.torch;
  memcpy(r.upg, player.upg, U_COUNT);
  EEPROM.put(RUN_ADDR, r);
}

// Reads the suspended run. False if there is none, or if it holds values a
// run can't have (EEPROM another sketch wrote over).
static bool runSaveRead(RunSave& r) {
  EEPROM.get(RUN_ADDR, r);
  if (r.magic != RUN_MAGIC || !r.depth || r.difficulty > 2) return false;
  if (!r.hp || r.hp > MAX_HP + 1 || r.shield > UPGRADE_MAX[U_SHIELD]) return false;
  for (uint8_t u = 0; u < U_COUNT; u++)
    if (r.upg[u] > UPGRADE_MAX[u]) return false;
  return true;
}

bool runSaveLoad() {
  RunSave r;
  if (!runSaveRead(r)) return false;
  worldNewRun(r.seed, r.difficulty);
  game.depth = r.depth;
  player.hp = r.hp;
  player.shield = r.shield;
  player.torch = r.torch;
  memcpy(player.upg, r.upg, U_COUNT);
  return true;
}

void runSaveClear() { EEPROM.update(RUN_ADDR, 0); }

uint8_t runSaveDepth() {
  RunSave r;
  return runSaveRead(r) ? r.depth : 0;
}

uint8_t runSaveMode() { return EEPROM.read(RUN_ADDR + offsetof(RunSave, difficulty)); }
