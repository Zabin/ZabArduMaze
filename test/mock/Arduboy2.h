// Desktop stand-in for the parts of Arduboy2 the game uses. Drawing goes to
// a screen buffer laid out like the real one (a byte is 8 pixels down), so
// the game can write to it directly and the sim can save screenshots. Text
// uses a tiny 3x5 font, so it is readable but not the real Arduboy font.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "avr/pgmspace.h"

typedef char __FlashStringHelper;
#define F(s) (s)
#define WHITE 1
#define BLACK 0
#define WIDTH 128
#define HEIGHT 64
#define LEFT_BUTTON  0x20
#define RIGHT_BUTTON 0x40
#define UP_BUTTON    0x80
#define DOWN_BUTTON  0x10
#define A_BUTTON     0x08
#define B_BUTTON     0x04
#define EEPROM_STORAGE_SPACE_START 16

long random(long lo, long hi);
long random(long hi);

extern uint8_t mockButtons;     // the pins, set by the sim each frame
extern uint8_t mockMidFrame;    // pins change by this XOR just after the next poll
extern uint8_t mockLed[3];
extern bool mockInverted;
extern int mockTones;

class Arduboy2Audio {
 public:
  bool en = true;
  bool enabled() { return en; }
  void on() { en = true; }
  void off() { en = false; }
  void saveOnOff() {}
};

class BeepPin1 {
 public:
  void begin() {}
  void tone(uint16_t, uint8_t) { mockTones++; }
  void timer() {}
  void noTone() {}
  static uint16_t freq(float hz) { return hz > 0 ? (uint16_t)(62500.0f / hz) : 0; }
};

class Arduboy2 {
 public:
  static uint8_t sBuffer[WIDTH * HEIGHT / 8];
  static uint8_t font5x7[256 * 5];   // filled by the sim from its 3x5 font
  uint16_t frameCount = 0;
  Arduboy2Audio audio;
  uint8_t currentButtonState = 0, previousButtonState = 0;

  void begin() { clear(); }
  void setFrameRate(uint8_t) {}
  void initRandomSeed() {}
  static unsigned long generateRandomSeed() { return 0xD4C3; }
  bool nextFrame() { frameCount++; return true; }
  // As in the real library: pressed() and buttonsState() read the pins,
  // justPressed() and justReleased() compare the last two polls.
  void pollButtons() {
    previousButtonState = currentButtonState;
    currentButtonState = mockButtons;
    mockButtons ^= mockMidFrame;
    mockMidFrame = 0;
  }
  bool pressed(uint8_t b) { return (mockButtons & b) == b; }
  uint8_t buttonsState() { return mockButtons; }
  bool justPressed(uint8_t b) { return (currentButtonState & b) && !(previousButtonState & b); }
  bool justReleased(uint8_t b) { return !(currentButtonState & b) && (previousButtonState & b); }
  void clear() { memset(sBuffer, 0, sizeof(sBuffer)); }
  void display() {}
  void setRGBled(uint8_t r, uint8_t g, uint8_t b) { mockLed[0] = r; mockLed[1] = g; mockLed[2] = b; }
  void invert(bool i) { mockInverted = i; }

  static bool getPixel(uint8_t x, uint8_t y) { return sBuffer[y / 8 * WIDTH + x] & (1 << (y & 7)); }
  static void drawPixel(int16_t x, int16_t y, uint8_t c) {
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
    uint8_t& b = sBuffer[y / 8 * WIDTH + x];
    b = c ? b | (1 << (y & 7)) : b & ~(1 << (y & 7));
  }
  static void fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) drawPixel(x + i, y + j, c);
  }
  static void drawRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t c) {
    for (int i = 0; i < w; i++) { drawPixel(x + i, y, c); drawPixel(x + i, y + h - 1, c); }
    for (int j = 0; j < h; j++) { drawPixel(x, y + j, c); drawPixel(x + w - 1, y + j, c); }
  }
  static void drawBitmap(int16_t x, int16_t y, const uint8_t* bmp, uint8_t w, uint8_t h, uint8_t c) {
    for (int i = 0; i < w; i++)
      for (int j = 0; j < h; j++)
        if (bmp[i + (j / 8) * w] & (1 << (j & 7))) drawPixel(x + i, y + j, c);
  }

  void setCursor(int16_t x, int16_t y) { cursor_x = x; cursor_y = y; }
  void setTextSize(uint8_t s) { textSize = s; }
  // Like the real one: 6x8 cells, black background.
  virtual size_t write(uint8_t c) {
    for (int i = 0; i < 6; i++)
      for (int j = 0; j < 8; j++)
        fillRect(cursor_x + i * textSize, cursor_y + j * textSize, textSize, textSize,
                 i < 5 && (font5x7[c * 5 + i] & (1 << j)));
    cursor_x += 6 * textSize;
    return 1;
  }
  void print(char ch) { write(ch); }
  void print(const char* s) { while (*s) print(*s++); }
  void print(long v) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%ld", v);
    print((const char*)buf);
  }
  void print(int v) { print((long)v); }
  void print(unsigned int v) { print((long)v); }
  void print(unsigned char v) { print((long)v); }
  void print(unsigned long v) { print((long)v); }

 protected:
  static int16_t cursor_x, cursor_y;
  static uint8_t textSize;
};
