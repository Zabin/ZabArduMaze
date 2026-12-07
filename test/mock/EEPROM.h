// Desktop stand-in for the Arduino EEPROM library.
#pragma once
#include <string.h>
#include <stdint.h>
struct MockEEPROM {
  uint8_t data[1024];
  MockEEPROM() { memset(data, 0xFF, sizeof(data)); }
  template <typename T> T& get(int addr, T& t) { memcpy(&t, data + addr, sizeof(T)); return t; }
  template <typename T> const T& put(int addr, const T& t) { memcpy(data + addr, &t, sizeof(T)); return t; }
  uint8_t read(int addr) { return data[addr]; }
  void update(int addr, uint8_t v) { data[addr] = v; }
};
extern MockEEPROM EEPROM;
