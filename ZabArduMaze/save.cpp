#include <Arduboy2.h>
#include <EEPROM.h>
#include "save.h"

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
