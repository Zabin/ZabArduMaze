// The Arduboy2 display with faster drawing. The library draws text and
// rectangles pixel by pixel, which took more than a frame on the busy
// screens; these work on whole bytes (8 pixels down) of the screen buffer.
#pragma once
#include <Arduboy2.h>

// How a sprite's black pixels are drawn.
enum Blend : uint8_t {
  BLEND_OVER,    // see-through: only the white pixels are drawn
  BLEND_SOLID,   // black, so the sprite reads clearly over what is behind it
  BLEND_INVERT   // black and white swapped, nothing see-through
};

class Screen : public Arduboy2 {
 public:
  // An 8x8 sprite from flash. Clipped at the screen edges.
  static void tile(int16_t x, int16_t y, const uint8_t* bmp, uint8_t blend) {
    strip(x, y, bmp, 8, blend);
  }
  // Replaces the library's: same pixels, faster.
  static void fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t color);
  // A black box with a white outline.
  static void box(int16_t x, int16_t y, uint8_t w, uint8_t h);
  // Text from flash at (x, y).
  void printAt(uint8_t x, uint8_t y, const __FlashStringHelper* text);
  // Every print() ends up here. Size 1 text is drawn fast, on black, without
  // newlines; other sizes go to the library.
  size_t write(uint8_t c) override;

 private:
  // w columns of 8 pixels from flash, low bit at the top.
  static void strip(int16_t x, int16_t y, const uint8_t* bmp, uint8_t w, uint8_t blend);
};

extern Screen arduboy;
