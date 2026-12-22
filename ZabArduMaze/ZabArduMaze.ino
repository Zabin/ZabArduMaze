// ZabArduMaze: a turn-based bomb-maze roguelike for the Arduboy.
//
// Controls in play:
//   D-pad      move one tile (hold to repeat). Walking into a bomb kicks it
//              if you have the kick upgrade.
//   A          drop a bomb
//   B (tap)    wait a turn, or detonate with the remote upgrade
//   B (hold)   pause: shows seed and upgrades, DOWN switches to the floor
//              map. A+B there quits the run.
// Every floor start is saved, so a run can be continued from the title.
#include <Arduboy2.h>
#include "screen.h"
#include "world.h"
#include "render.h"
#include "feedback.h"
#include "save.h"

Screen arduboy;

enum State : uint8_t { ST_TITLE, ST_INTRO, ST_PLAY, ST_PAUSE, ST_DEAD };
enum MenuRow : uint8_t { ROW_START, ROW_MODE, ROW_SEED, ROW_SOUND };

static uint8_t state = ST_TITLE;
static uint8_t menu;               // title MenuRow
static uint16_t seed;
static uint8_t difficulty = 1;
static uint8_t timer;              // frames on the intro or death screen
static uint8_t repeatTimer;        // held-direction repeat
static uint8_t bHeld;              // frames B has been held
static bool newBest;
static bool pauseMap;              // pause shows the map page
static uint16_t mapSeed;           // seed of the floor behind the title (0 = redraw)

#define HOLD_PAUSE 30     // frames of holding B that open the pause screen
#define REPEAT_FIRST 14   // frames until a held direction repeats
#define REPEAT_NEXT 7     // and between repeats after that

static uint16_t randomSeed16() {
  fxSeed(arduboy.frameCount);   // when the button was pressed adds entropy
  uint16_t s = fxRand();
  return s ? s : 1;
}

// ---------------------------------------------------------------- input

// Is this button down, in the state polled at the start of the frame? Use
// this, not arduboy.pressed(): that reads the pins again, so a button that
// goes down mid-frame would count here now and in justPressed() next frame.
static bool held(uint8_t button) { return arduboy.currentButtonState & button; }

// Returns a direction on press, then repeats while held. NONE otherwise.
static uint8_t readDirection() {
  static const uint8_t BTN[4] PROGMEM = { UP_BUTTON, RIGHT_BUTTON, DOWN_BUTTON, LEFT_BUTTON };
  uint8_t down = NONE;
  for (uint8_t d = 0; d < 4; d++) {
    uint8_t button = pgm_read_byte(&BTN[d]);
    if (arduboy.justPressed(button)) {
      repeatTimer = REPEAT_FIRST;
      return d;
    }
    if (down == NONE && held(button)) down = d;
  }
  if (down == NONE || --repeatTimer) return NONE;
  repeatTimer = REPEAT_NEXT;
  return down;
}

// ---------------------------------------------------------------- flow

// Shows the title. Its backdrop is redrawn, as playing overwrote the map.
static void enterTitle() {
  mapSeed = 0;
  state = ST_TITLE;
}

// Builds game.depth's floor and shows its intro.
static void enterFloor() {
  worldNewFloor();
  runSaveWrite();
  timer = 0;
  state = ST_INTRO;
}

static void startRun() {
  save.lastSeed = seed;
  save.runs++;
  saveWrite();
  worldNewRun(seed, difficulty);
  newBest = false;
  fbReset();
  enterFloor();
}

// CONTINUE: restart the suspended run at the floor it was saved on.
static void continueRun() {
  if (!runSaveLoad()) return;
  difficulty = game.difficulty;
  seed = game.runSeed;
  newBest = false;
  fbReset();
  enterFloor();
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
    if (game.depth < 255) game.depth++;   // floor 255 leads to floor 255
    recordDepth();
    enterFloor();
  } else if (result == TURN_DEAD) {
    runSaveClear();
    recordDepth();
    fbReset();
    fbDeath();
    timer = 0;
    state = ST_DEAD;
  }
}

// ---------------------------------------------------------------- states

static void titleInput(uint8_t saved) {
  if (arduboy.justPressed(UP_BUTTON) && menu > ROW_START) menu--;
  if (arduboy.justPressed(DOWN_BUTTON) && menu < ROW_SOUND) menu++;

  int8_t change = arduboy.justPressed(RIGHT_BUTTON) ? 1 : arduboy.justPressed(LEFT_BUTTON) ? -1 : 0;
  if (change) {
    if (menu == ROW_MODE) difficulty = (difficulty + 3 + change) % 3;
    if (menu == ROW_SEED) { seed += change; if (!seed) seed += change; }   // 0 is not a seed
    if (menu == ROW_SOUND) {
      if (arduboy.audio.enabled()) arduboy.audio.off(); else arduboy.audio.on();
      arduboy.audio.saveOnOff();
    }
  }

  // With a suspended run, the first row is CONTINUE: B there drops it and
  // starts a new run with the settings below. That is the only way to drop
  // it here, so A resumes it from every row but SEED.
  if (arduboy.justPressed(A_BUTTON)) {
    if (menu == ROW_SEED) seed = randomSeed16();
    else if (saved) continueRun();
    else startRun();
  } else if (arduboy.justPressed(B_BUTTON)) {
    if (menu == ROW_SEED && save.lastSeed) seed = save.lastSeed;
    else if (menu == ROW_START && saved) startRun();
  }
}

static void updateTitle() {
  uint8_t saved = runSaveDepth();
  titleInput(saved);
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
  if (saved) {
    arduboy.printAt(8, 26, F("CONTINUE D"));
    arduboy.print(saved);
    arduboy.print(' ');
    printMode(runSaveMode());
  } else {
    arduboy.printAt(8, 26, F("START"));
  }
  arduboy.printAt(8, 34, F("MODE  "));
  printMode(difficulty);
  arduboy.print(F("  BEST "));
  arduboy.print(save.best[difficulty]);
  arduboy.printAt(8, 42, F("SEED  "));
  printHex4(seed);
  arduboy.printAt(8, 50, F("SOUND "));
  arduboy.print(arduboy.audio.enabled() ? F("ON") : F("OFF"));

  if (menu == ROW_SEED) {
    arduboy.printAt(0, 57, F("A:NEW  B:LAST  <>:+-1"));
  } else if (saved && menu == ROW_START) {
    arduboy.printAt(0, 57, F("A:CONTINUE  B:NEW RUN"));
  } else {
    arduboy.printAt(0, 57, F("RUNS "));
    arduboy.print(save.runs);
  }
}

static void updateIntro() {
  arduboy.setTextSize(2);
  arduboy.printAt(22, 12, F("DEPTH "));
  arduboy.print(game.depth);
  arduboy.setTextSize(1);
  arduboy.setCursor(22, 36);
  printModifier(game.floor.modifier);
  arduboy.printAt(0, 57, F("SEED "));
  printHex4(game.runSeed);
  arduboy.print(' ');
  printMode(game.difficulty);

  if (++timer > 90 || arduboy.justPressed(A_BUTTON)) {
    state = ST_PLAY;
    repeatTimer = REPEAT_FIRST;
    bHeld = 0;
  }
}

static void updatePlay() {
  uint8_t result = TURN_NONE;

  // B: tap to wait or detonate, hold to pause.
  if (held(B_BUTTON)) {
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

static void updatePause() {
  if (arduboy.justPressed(DOWN_BUTTON)) pauseMap = !pauseMap;
  drawPause(pauseMap);
  if (held(A_BUTTON) && held(B_BUTTON)) {
    runSaveClear();   // quitting ends the run, like dying
    fbReset();
    enterTitle();
    return;
  }
  if (arduboy.justReleased(B_BUTTON)) {
    bHeld = 0;
    state = ST_PLAY;
  }
}

static void updateDead() {
  arduboy.setTextSize(2);
  arduboy.printAt(16, 4, F("YOU DIED"));
  arduboy.setTextSize(1);
  arduboy.printAt(16, 26, F("DEPTH "));
  arduboy.print(game.depth);
  arduboy.printAt(16, 35, F("BEST  "));
  arduboy.print(save.best[game.difficulty]);
  if (newBest) {
    arduboy.printAt(16, 44, F("NEW BEST!"));
  }
  arduboy.printAt(0, 57, F("A:TITLE  B:RETRY"));

  if (++timer < 30) return;   // ignore buttons briefly so a held key does not skip
  if (timer > 200) timer = 30;
  if (arduboy.justPressed(A_BUTTON)) {
    seed = randomSeed16();
    enterTitle();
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
