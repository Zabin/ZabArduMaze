// Drawing: the map view with fog of war, the HUD, pause and title art.
#pragma once
#include <stdint.h>

void drawGame();
void drawPause(bool map);   // map: the floor map page, otherwise the info page
void drawTitleBackdrop();
void drawLogo();

// Text at the cursor.
void printHex4(uint16_t v);
void printModifier(uint8_t m);
void printMode(uint8_t difficulty);
