// Drawing for the Arduboy screen.
#pragma once
#include <stdint.h>

void drawGame();
void drawTitleBackdrop();
void drawLogo();
void drawPause(bool map);   // map: the floor map page (DOWN toggles it)
void printHex4(uint16_t v);
void printModifier(uint8_t m);
void printMode(uint8_t difficulty);
