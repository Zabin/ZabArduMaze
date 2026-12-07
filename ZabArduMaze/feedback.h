// LED, sound and screen effects. Game logic calls the fb* event functions;
// feedback.cpp (Arduboy) plays them, test/stub_feedback.cpp ignores them.
#pragma once
#include <stdint.h>

void fbBlast();     // explosion: LED flash, noise burst, flash frame, shake
void fbHurt();      // player lost HP
void fbShield();    // shield absorbed a hit
void fbPickup();    // picked up an upgrade
void fbFizzle();    // tried to bomb in water
void fbStairs();    // went down the stairs
void fbHunterSoon(); // the hunter will arrive soon (30 turns)
void fbHunter();    // the hunter has arrived

// Arduboy only (feedback.cpp): per-frame effects driver.
void fbBegin();
void fbReset();
void fbFrame(bool playing);   // call once per frame; playing = show fuse blink
int8_t fbShakeX();
int8_t fbShakeY();
bool fbBlastVisible();        // draw the blast overlay this frame
bool fbBanner();              // draw the "something stirs" banner this frame
