// LED, sound and screen effects. Game logic calls the fb* event functions;
// feedback.cpp (Arduboy) plays them, test/stub_feedback.cpp ignores them.
#pragma once
#include <stdint.h>

void fbBlast();     // explosion: LED flash, noise burst, flash frame, shake
void fbHurt();      // player lost HP
void fbShield();    // shield absorbed a hit
void fbPickup(uint8_t type); // picked up an item (Upgrade): jingle and toast
void fbStairs();    // went down the stairs
void fbHunterSoon(); // the hunter will arrive soon (30 turns)
void fbHunter();    // the hunter has arrived

// Arduboy only (feedback.cpp): per-frame effects driver.
void fbBegin();
void fbReset();
void fbFrame(bool playing);   // call once per frame; playing = show fuse blink
int8_t fbShakeX();
uint16_t fxRand();            // random for effects and new seeds (not the map PRNG)
void fxSeed(uint16_t s);
int8_t fbShakeY();
bool fbBlastVisible();        // draw the blast overlay this frame
bool fbBanner();              // draw the "something stirs" banner this frame
#define TOAST_FRAMES 80
uint8_t fbToast(uint8_t& type); // frames left of the pickup toast (0 = none), and its item
void fbTitle();               // title tune
void fbDeath();               // death tune and red LED
