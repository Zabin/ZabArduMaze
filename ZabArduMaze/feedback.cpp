// LED, sound and screen effects for the Arduboy.
#include <Arduboy2.h>
#include <Arduboy2Beep.h>
#include "feedback.h"
#include "world.h"

extern Arduboy2 arduboy;
static BeepPin1 beep;

static uint8_t flashFrames, shakeFrames, noiseFrames, blastFrames;
static uint8_t hunterFrames, bannerFrames;
static uint8_t ledFrames, ledR, ledG, ledB;
static uint8_t blinkTimer;
static int8_t shakeX, shakeY;
static bool inverted;

static void sound(uint16_t count, uint8_t duration) {
  if (arduboy.audio.enabled()) beep.tone(count, duration);
}

static void led(uint8_t r, uint8_t g, uint8_t b, uint8_t frames) {
  ledR = r; ledG = g; ledB = b;
  ledFrames = frames;
}

void fbBegin() { beep.begin(); }

void fbReset() {
  flashFrames = shakeFrames = noiseFrames = blastFrames = ledFrames = blinkTimer = 0;
  hunterFrames = bannerFrames = 0;
  shakeX = shakeY = 0;
  if (inverted) arduboy.invert(false);
  inverted = false;
  beep.noTone();
  arduboy.setRGBled(0, 0, 0);
}

// Explosion: LED flash, noise burst, one inverted flash frame, screen shake.
void fbBlast() {
  flashFrames = 2;
  shakeFrames = 10;
  noiseFrames = 12;
  blastFrames = 14;
  led(255, 96, 0, 8);
}

void fbHurt() {
  led(255, 0, 0, 14);
  if (shakeFrames < 4) shakeFrames = 4;
  if (!noiseFrames) sound(beep.freq(220), 10);
}

void fbShield() { led(0, 0, 255, 12); sound(beep.freq(880), 6); }
void fbPickup() { led(0, 255, 0, 12); sound(beep.freq(1320), 8); }
void fbFizzle() { sound(beep.freq(150), 6); }
void fbStairs() { led(0, 64, 255, 20); sound(beep.freq(660), 12); }

// Hunter warning: a low growl and a dim purple pulse.
void fbHunterSoon() { led(80, 0, 120, 20); sound(beep.freq(110), 20); }

// Hunter arrival: purple LED, a falling three-note moan, a shake, a banner.
void fbHunter() {
  led(160, 0, 255, 40);
  hunterFrames = 36;
  bannerFrames = 90;
  if (shakeFrames < 6) shakeFrames = 6;
}

int8_t fbShakeX() { return shakeX; }
int8_t fbShakeY() { return shakeY; }
bool fbBlastVisible() { return blastFrames; }
bool fbBanner() { return bannerFrames; }

void fbFrame(bool playing) {
  beep.timer();

  // Flash frame: invert the display for a couple of frames.
  if (flashFrames) {
    flashFrames--;
    if (!inverted) { arduboy.invert(true); inverted = true; }
  } else if (inverted) {
    arduboy.invert(false);
    inverted = false;
  }

  if (shakeFrames) {
    shakeFrames--;
    shakeX = random(-2, 3);
    shakeY = random(-2, 3);
  } else {
    shakeX = shakeY = 0;
  }

  if (blastFrames) blastFrames--;
  if (bannerFrames) bannerFrames--;

  // Hunter moan: three falling notes, 12 frames each.
  if (hunterFrames) {
    if (hunterFrames % 12 == 0 && !noiseFrames)
      sound(beep.freq(hunterFrames == 36 ? 330 : hunterFrames == 24 ? 247 : 165), 11);
    hunterFrames--;
  }

  // Noise burst: a new random low pitch every frame.
  if (noiseFrames) {
    noiseFrames--;
    sound(beep.freq(random(80, 600)), 2);
  }

  // LED: event colours win, otherwise the fuse blink.
  uint8_t r = 0, g = 0, b = 0;
  if (ledFrames) {
    ledFrames--;
    r = ledR; g = ledG; b = ledB;
  } else if (playing) {
    uint8_t f = minFuse();
    if (f != NONE) {
      // Blink and tick faster as the fuse runs down.
      uint8_t period = f >= 3 ? 40 : (f == 2 ? 20 : 8);
      if (++blinkTimer >= period) {
        blinkTimer = 0;
        if (!noiseFrames) sound(beep.freq(f <= 1 ? 1800 : 1200), 2);
      }
      if (blinkTimer < 3) r = 180;
    } else {
      blinkTimer = 0;
    }
  }
  arduboy.setRGBled(r, g, b);
}
