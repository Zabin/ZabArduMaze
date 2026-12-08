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
// Title ignores buttons until all are up. Quitting with A+B could
// otherwise start a run: pressed() reads the pins live, justPressed() the
// state polled at the start of the frame, so an A that went down mid-frame
// quits the pause and then counts as a fresh press on the title.
static bool titleWait;
static uint16_t mapSeed;           // seed of the floor behind the title (0 = redraw)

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
  runSaveWrite();
  fbReset();
  newBest = false;
  timer = 0;
  state = ST_INTRO;
}

// CONTINUE: restart the suspended run at the floor it was saved on.
static void continueRun() {
  if (!runSaveLoad()) return;
  difficulty = game.difficulty;
  seed = game.runSeed;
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
    runSaveWrite();   // save point: switch off now and CONTINUE from here
    timer = 0;
    state = ST_INTRO;
  } else if (result == TURN_DEAD) {
    runSaveClear();
    recordDepth();
    fbReset();
    fbDeath();
    arduboy.setRGBled(255, 0, 0);
    timer = 0;
    state = ST_DEAD;
  }
}

// ---------------------------------------------------------------- states

static void titleInput(uint8_t saved) {
  if (arduboy.justPressed(UP_BUTTON) && menu > 0) menu--;
  if (arduboy.justPressed(DOWN_BUTTON) && menu < 3) menu++;
  int8_t change = arduboy.justPressed(RIGHT_BUTTON) ? 1 : (arduboy.justPressed(LEFT_BUTTON) ? -1 : 0);

  if (menu == 1 && change) difficulty = (difficulty + 3 + change) % 3;
  if (menu == 2 && change) { seed += change; if (!seed) seed += change; }
  if (menu == 3 && change) {
    if (arduboy.audio.enabled()) arduboy.audio.off(); else arduboy.audio.on();
    arduboy.audio.saveOnOff();
  }
  // With a suspended run, the first row is CONTINUE: A resumes it, B drops
  // it and starts a new run with the settings below.
  if (arduboy.justPressed(A_BUTTON)) {
    if (menu == 2) seed = randomSeed16();   // A on the seed: new random seed
    else if (saved && menu == 0) continueRun();
    else startRun();
  }
  if (saved && menu == 0 && arduboy.justPressed(B_BUTTON)) startRun();
  if (arduboy.justPressed(B_BUTTON) && menu == 2 && save.lastSeed) seed = save.lastSeed;
}

static void updateTitle() {
  if (titleWait && !arduboy.buttonsState()) titleWait = false;
  uint8_t saved = runSaveDepth();
  if (!titleWait) titleInput(saved);
  if (state != ST_TITLE) return;   // a run started

  // Behind the menu: the first floor of the seed shown, so changing the
  // seed changes the maze. Generation takes a few frames.
  if (mapSeed != seed) {
    mapSeed = seed;
    generateFloor(floorSeed(seed, 1), 1, game.floor);
  }
  drawTitleBackdrop();
  drawLogo();

  arduboy.setCursor(0, 26 + menu * 8);
  arduboy.print('>');
  arduboy.setCursor(8, 26);
  if (saved) {
    arduboy.print(F("CONTINUE D"));
    arduboy.print(saved);
    arduboy.print(' ');
    printMode(runSaveMode());
  } else {
    arduboy.print(F("START"));
  }
  arduboy.setCursor(8, 34);
  arduboy.print(F("MODE  "));
  printMode(difficulty);
  arduboy.print(F("  BEST "));
  arduboy.print(save.best[difficulty]);
  arduboy.setCursor(8, 42);
  arduboy.print(F("SEED  "));
  printHex4(seed);
  arduboy.setCursor(8, 50);
  arduboy.print(F("SOUND "));
  arduboy.print(arduboy.audio.enabled() ? F("ON") : F("OFF"));

  arduboy.setCursor(0, 57);
  if (menu == 2) arduboy.print(F("A:NEW  B:LAST  <>:+-1"));
  else if (saved && menu == 0) arduboy.print(F("A:CONTINUE  B:NEW RUN"));
  else { arduboy.print(F("RUNS ")); arduboy.print(save.runs); }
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
    runSaveClear();   // quitting ends the run, like dying
    fbReset();
    state = ST_TITLE;
    titleWait = true;
    mapSeed = 0;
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
    titleWait = true;
    mapSeed = 0;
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
  fbTitle();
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
