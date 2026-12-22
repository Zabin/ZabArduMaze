// LED, sound and screen effects. Game logic calls the fb* event functions;
// feedback.cpp (Arduboy) plays them, test/stub_feedback.cpp counts them.
#pragma once
#include <stdint.h>

// ---------------------------------------------------------------- game events
void fbBlast();                 // explosion: LED flash, noise, flash frame, shake
void fbHurt();                  // player lost HP
void fbShield();                // shield absorbed a hit
void fbPickup(uint8_t type);    // picked up an item (Upgrade): jingle and toast
void fbStairs();                // went down the stairs
void fbHunterSoon();            // the hunter will arrive soon (30 turns)
void fbHunter();                // the hunter has arrived

// ---------------------------------------------------------------- Arduboy only
void fbBegin();
void fbReset();                 // stop everything
void fbFrame(bool playing);     // call once per frame; playing = show the fuse blink
void fbTitle();                 // title tune
void fbDeath();                 // death tune and red LED

// What to draw this frame.
int8_t fbShakeX();
int8_t fbShakeY();
bool fbBlastVisible();          // the blast overlay
bool fbBanner();                // the "something stirs" banner
#define TOAST_FRAMES 80
uint8_t fbToast(uint8_t& type); // frames left of the pickup toast (0 = none), and its item

// Random numbers for effects and new seeds (not the map PRNG).
uint16_t fxRand();
void fxSeed(uint16_t s);
