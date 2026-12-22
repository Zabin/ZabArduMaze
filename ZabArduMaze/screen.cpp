#include "screen.h"

void Screen::strip(int16_t x, int16_t y, const uint8_t* bmp, uint8_t w, uint8_t blend) {
  if (y <= -8 || y >= HEIGHT) return;
  int8_t page = y >> 3;               // -1 when the top is cut off
  uint8_t shift = 1 << (y & 7);       // multiplying by this shifts a column down
  uint16_t clear = blend == BLEND_OVER ? 0 : 0xFF * shift;
  int16_t i = page * WIDTH + x;
  for (; w; w--, x++, i++, bmp++) {
    if (x < 0 || x >= WIDTH) continue;
    uint8_t column = pgm_read_byte(bmp);
    if (blend == BLEND_INVERT) column = ~column;
    uint16_t set = column * shift;    // low byte: this page, high byte: the next
    if (page >= 0) sBuffer[i] = (sBuffer[i] & ~(uint8_t)clear) | (uint8_t)set;
    if (page < HEIGHT / 8 - 1)
      sBuffer[i + WIDTH] = (sBuffer[i + WIDTH] & ~(uint8_t)(clear >> 8)) | (uint8_t)(set >> 8);
  }
}

void Screen::fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t color) {
  int16_t x2 = x + w, y2 = y + h;     // one past the end
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x2 > WIDTH) x2 = WIDTH;
  if (y2 > HEIGHT) y2 = HEIGHT;
  if (x >= x2) return;
  while (y < y2) {
    uint8_t page = y >> 3;
    uint8_t mask = 0xFF << (y & 7);
    int16_t next = (page + 1) * 8;
    if (next > y2) mask &= 0xFF >> (next - y2);
    uint8_t* p = sBuffer + page * WIDTH + x;
    for (uint8_t n = x2 - x; n; n--, p++) *p = color ? *p | mask : *p & ~mask;
    y = next;
  }
}

void Screen::box(int16_t x, int16_t y, uint8_t w, uint8_t h) {
  fillRect(x, y, w, h, WHITE);
  fillRect(x + 1, y + 1, w - 2, h - 2, BLACK);
}

void Screen::printAt(uint8_t x, uint8_t y, const __FlashStringHelper* text) {
  setCursor(x, y);
  print(text);
}

size_t Screen::write(uint8_t c) {
  if (textSize != 1) return Arduboy2::write(c);
  strip(cursor_x, cursor_y, &font5x7[c * 5], 5, BLEND_SOLID);
  fillRect(cursor_x + 5, cursor_y, 1, 8, BLACK);   // space between letters
  cursor_x += 6;
  return 1;
}
