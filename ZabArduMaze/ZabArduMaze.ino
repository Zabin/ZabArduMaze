// ZabArduMaze: a turn-based bomb-maze roguelike for the Arduboy.
//
// Controls in play:
//   D-pad      move one tile (hold to repeat). Walking into a bomb kicks it
//              if you have the kick upgrade.
//   A          drop a bomb
//   B (tap)    wait a turn, or detonate with the remote upgrade
//   B (hold)   pause: shows seed and upgrades. A+B there quits the run.
#include <Arduboy2.h>
#include "world.h"
#include "render.h"
#include "feedback.h"
#include "save.h"

Arduboy2 arduboy;

enum State : uint8_t { ST_TITLE, ST_INTRO, ST_PLAY, ST_PAUSE, ST_DEAD };

static uint8_t state = ST_TITLE;
static uint8_t menu;               // title menu row
static uint16_t seed;
static uint8_t difficulty = 1;
static uint8_t timer;              // intro timer
static uint8_t repeatTimer;        // held-direction repeat
static uint8_t bHeld;              // frames B has been held
static bool newBest;

#define HOLD_PAUSE 30

static uint16_t randomSeed16() {
  fxSeed(arduboy.frameCount);   // when the button was pressed adds entropy
  uint16_t s = fxRand();
  return s ? s : 1;
}

// ---------------------------------------------------------------- input

// Returns a direction on press, then repeats while held. NONE otherwise.
static uint8_t readDirection() {
  static const uint8_t BTN[4] = { UP_BUTTON, RIGHT_BUTTON, DOWN_BUTTON, LEFT_BUTTON };
  for (uint8_t d = 0; d < 4; d++) {
    if (arduboy.justPressed(BTN[d])) {
      repeatTimer = 14;
      return d;
    }
  }
  for (uint8_t d = 0; d < 4; d++) {
    if (arduboy.pressed(BTN[d])) {
      if (--repeatTimer == 0) {
        repeatTimer = 7;
        return d;
      }
      return NONE;
    }
  }
  return NONE;
}

// ---------------------------------------------------------------- flow

static void startRun() {
  save.lastSeed = seed;
  save.runs++;
  saveWrite();
  worldNewRun(seed, difficulty);
  worldNewFloor();
  fbReset();
  newBest = false;
  timer = 0;
  state = ST_INTRO;
}

static void recordDepth() {
  if (game.depth > save.best[difficulty]) {
    save.best[difficulty] = game.depth;
    newBest = true;
    saveWrite();
  }
}

static void handleTurn(uint8_t result) {
  if (result == TURN_DESCEND) {
    game.depth++;
    recordDepth();
    worldNewFloor();
    timer = 0;
    state = ST_INTRO;
  } else if (result == TURN_DEAD) {
    recordDepth();
    fbReset();
    arduboy.setRGBled(255, 0, 0);
    timer = 0;
    state = ST_DEAD;
  }
}

// ---------------------------------------------------------------- states

static void updateTitle() {
  if (arduboy.justPressed(UP_BUTTON) && menu > 0) menu--;
  if (arduboy.justPressed(DOWN_BUTTON) && menu < 3) menu++;
  int8_t change = arduboy.justPressed(RIGHT_BUTTON) ? 1 : (arduboy.justPressed(LEFT_BUTTON) ? -1 : 0);

  if (menu == 1 && change) difficulty = (difficulty + 3 + change) % 3;
  if (menu == 2 && change) { seed += change; if (!seed) seed += change; }
  if (menu == 3 && change) {
    if (arduboy.audio.enabled()) arduboy.audio.off(); else arduboy.audio.on();
    arduboy.audio.saveOnOff();
  }
  if (arduboy.justPressed(A_BUTTON)) {
    if (menu == 2) seed = randomSeed16();   // A on the seed: new random seed
    else startRun();
  }
  if (arduboy.justPressed(B_BUTTON) && menu == 2 && save.lastSeed) seed = save.lastSeed;

  arduboy.setTextSize(2);
  arduboy.setCursor(16, 0);
  arduboy.print(F("BOMBMAZE"));
  arduboy.setTextSize(1);

  arduboy.setCursor(0, 20 + menu * 9);
  arduboy.print('>');
  arduboy.setCursor(8, 20);
  arduboy.print(F("START"));
  arduboy.setCursor(8, 29);
  arduboy.print(F("MODE  "));
  printMode(difficulty);
  arduboy.print(F("  BEST "));
  arduboy.print(save.best[difficulty]);
  arduboy.setCursor(8, 38);
  arduboy.print(F("SEED  "));
  printHex4(seed);
  arduboy.setCursor(8, 47);
  arduboy.print(F("SOUND "));
  arduboy.print(arduboy.audio.enabled() ? F("ON") : F("OFF"));

  arduboy.setCursor(0, 57);
  if (menu == 2) arduboy.print(F("A:NEW  B:LAST  <>:+-1"));
  else arduboy.print(F("RUNS "));
  if (menu != 2) arduboy.print(save.runs);
}

static void updateIntro() {
  arduboy.setTextSize(2);
  arduboy.setCursor(22, 12);
  arduboy.print(F("DEPTH "));
  arduboy.print(game.depth);
  arduboy.setTextSize(1);
  arduboy.setCursor(22, 36);
  printModifier(game.floor.modifier);
  arduboy.setCursor(0, 57);
  arduboy.print(F("SEED "));
  printHex4(game.runSeed);
  arduboy.print(' ');
  printMode(game.difficulty);

  if (++timer > 90 || arduboy.justPressed(A_BUTTON)) {
    state = ST_PLAY;
    repeatTimer = 14;
    bHeld = 0;
  }
}

static void updatePlay() {
  uint8_t result = TURN_NONE;

  // B: tap to wait or detonate, hold to pause.
  if (arduboy.pressed(B_BUTTON)) {
    if (bHeld < 255) bHeld++;
    if (bHeld == HOLD_PAUSE) state = ST_PAUSE;
  } else {
    if (bHeld && bHeld < HOLD_PAUSE) result = worldPlayerAction(A_B);
    bHeld = 0;
  }

  if (state == ST_PLAY && result == TURN_NONE) {
    if (arduboy.justPressed(A_BUTTON)) {
      result = worldPlayerAction(A_BOMB);
    } else {
      uint8_t d = readDirection();
      if (d != NONE) result = worldPlayerAction(d);
    }
  }
  handleTurn(result);
  if (state == ST_PLAY || state == ST_PAUSE) drawGame();
}

static bool pauseMap;

static void updatePause() {
  if (arduboy.justPressed(DOWN_BUTTON)) pauseMap = !pauseMap;
  drawPause(pauseMap);
  if (arduboy.pressed(A_BUTTON) && arduboy.pressed(B_BUTTON)) {
    fbReset();
    state = ST_TITLE;
    return;
  }
  if (arduboy.justReleased(B_BUTTON)) {
    bHeld = 0;
    state = ST_PLAY;
  }
}

static void updateDead() {
  arduboy.setTextSize(2);
  arduboy.setCursor(16, 4);
  arduboy.print(F("YOU DIED"));
  arduboy.setTextSize(1);
  arduboy.setCursor(16, 26);
  arduboy.print(F("DEPTH "));
  arduboy.print(game.depth);
  arduboy.setCursor(16, 35);
  arduboy.print(F("BEST  "));
  arduboy.print(save.best[game.difficulty]);
  if (newBest) {
    arduboy.setCursor(16, 44);
    arduboy.print(F("NEW BEST!"));
  }
  arduboy.setCursor(0, 57);
  arduboy.print(F("A:TITLE  B:RETRY"));

  if (++timer == 20) arduboy.setRGBled(0, 0, 0);
  if (timer < 30) return;   // ignore buttons briefly so a held key does not skip
  if (timer > 200) timer = 30;
  if (arduboy.justPressed(A_BUTTON)) {
    seed = randomSeed16();
    state = ST_TITLE;
  } else if (arduboy.justPressed(B_BUTTON)) {
    startRun();   // same seed again
  }
}

// ---------------------------------------------------------------- main

void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  fbBegin();
  fxSeed((uint16_t)arduboy.generateRandomSeed());
  saveLoad();
  seed = randomSeed16();
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  fbFrame(state == ST_PLAY);
  arduboy.clear();

  switch (state) {
    case ST_TITLE: updateTitle(); break;
    case ST_INTRO: updateIntro(); break;
    case ST_PLAY:  updatePlay(); break;
    case ST_PAUSE: updatePause(); break;
    case ST_DEAD:  updateDead(); break;
  }
  arduboy.display();
}
