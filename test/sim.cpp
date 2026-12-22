// Runs the real sketch (ZabArduMaze.ino) on the desktop against the Arduboy2
// mock, with scripted button presses, and saves screenshots as PGM files.
// Build and run with:  make -C test sim
#include "mock/Arduboy2.h"
#include "mock/EEPROM.h"
#include <stdio.h>
#include <vector>
#include <string>

uint8_t mockButtons, mockMidFrame, mockLed[3];
bool mockInverted;
int mockTones;
MockEEPROM EEPROM;
uint8_t Arduboy2::sBuffer[WIDTH * HEIGHT / 8];
uint8_t Arduboy2::font5x7[256 * 5];
int16_t Arduboy2::cursor_x, Arduboy2::cursor_y;
uint8_t Arduboy2::textSize = 1;

long random(long lo, long hi) { return lo + rand() % (hi - lo); }
long random(long hi) { return rand() % hi; }

// Tiny 3x5 font: each glyph is 5 rows of 3 bits.
static const char* glyph(char c) {
  switch (c) {
    case '0': return "111101101101111"; case '1': return "010110010010111";
    case '2': return "111001111100111"; case '3': return "111001111001111";
    case '4': return "101101111001001"; case '5': return "111100111001111";
    case '6': return "111100111101111"; case '7': return "111001010010010";
    case '8': return "111101111101111"; case '9': return "111101111001111";
    case 'A': return "010101111101101"; case 'B': return "110101110101110";
    case 'C': return "011100100100011"; case 'D': return "110101101101110";
    case 'E': return "111100110100111"; case 'F': return "111100110100100";
    case 'G': return "011100101101011"; case 'H': return "101101111101101";
    case 'I': return "111010010010111"; case 'J': return "001001001101010";
    case 'K': return "101101110101101"; case 'L': return "100100100100111";
    case 'M': return "101111111101101"; case 'N': return "110101101101101";
    case 'O': return "010101101101010"; case 'P': return "110101110100100";
    case 'Q': return "010101101110011"; case 'R': return "110101110101101";
    case 'S': return "011100010001110"; case 'T': return "111010010010010";
    case 'U': return "101101101101111"; case 'V': return "101101101101010";
    case 'W': return "101101111111101"; case 'X': return "101101010101101";
    case 'Y': return "101101010010010"; case 'Z': return "111001010100111";
    case '>': return "100010001010100"; case '<': return "001010100010001";
    case ':': return "000010000010000"; case '+': return "000010111010000";
    case '-': return "000000111000000"; case '!': return "010010010000010";
    default:  return "000000000000000";
  }
}

// Packs the glyphs above into the library's font layout: 5 columns per
// character, low bit at the top, one blank pixel above and to the left.
static bool fillFont() {
  for (int c = 0; c < 128; c++) {
    const char* g = glyph(c);
    for (int i = 0; i < 15; i++)
      if (g[i] == '1') Arduboy2::font5x7[c * 5 + 1 + i % 3] |= 2 << (i / 3);
  }
  return true;
}
static bool fontReady = fillFont();

#include "../ZabArduMaze/ZabArduMaze.ino"

// ---------------------------------------------------------------- harness

static int shots = 0;
static void screenshot(const char* name) {
  char path[128];
  snprintf(path, sizeof(path), "test/shots/%02d_%s.pgm", shots++, name);
  FILE* f = fopen(path, "wb");
  if (!f) { printf("cannot write %s\n", path); return; }
  fprintf(f, "P5\n128 64\n255\n");
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 128; x++) {
      uint8_t v = arduboy.getPixel(x, y) ? 255 : 0;
      if (mockInverted) v = 255 - v;
      fputc(v, f);
    }
  fclose(f);
  printf("  saved %s\n", path);
}

static void frame(uint8_t buttons) {
  mockButtons = buttons;
  loop();
}

static void press(uint8_t b, int hold = 1) {
  for (int i = 0; i < hold; i++) frame(b);
  frame(0);
}

// Direction toward the stairs, using a BFS that treats soft blocks as open.
static int stepToStairs() {
  std::vector<int> dist(MAP_W * MAP_H, -1);
  std::vector<int> q(1, game.floor.stairsY * MAP_W + game.floor.stairsX);
  dist[q[0]] = 0;
  for (size_t h = 0; h < q.size(); h++) {
    int c = q[h], x = c % MAP_W, y = c / MAP_W;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], ny = y + DY[d];
      if (!inMap(nx, ny) || getTile(nx, ny) == T_HARD) continue;
      if (dist[ny * MAP_W + nx] >= 0) continue;
      dist[ny * MAP_W + nx] = dist[c] + 1;
      q.push_back(ny * MAP_W + nx);
    }
  }
  int best = -1, bestD = 1 << 30;
  for (int d = 0; d < 4; d++) {
    int n = (player.y + DY[d]) * MAP_W + player.x + DX[d];
    if (dist[n] >= 0 && dist[n] < bestD) { bestD = dist[n]; best = d; }
  }
  return best;
}

static const uint8_t DIR_BTN[4] = { UP_BUTTON, RIGHT_BUTTON, DOWN_BUTTON, LEFT_BUTTON };

static int failures = 0;
#define EXPECT(cond, what) \
  do { if (!(cond)) { failures++; printf("FAIL: %s\n", what); } } while (0)

static bool ledIs(uint8_t r, uint8_t g, uint8_t b) {
  return mockLed[0] == r && mockLed[1] == g && mockLed[2] == b;
}

// A fresh run in ST_PLAY on an empty floor with no enemies or items.
static void openFloor() {
  difficulty = 1;
  startRun();
  frame(0);
  press(A_BUTTON);              // skip the intro
  enemiesClear();
  memset(items, 0, sizeof(items));
  for (int y = 1; y < MAP_H - 1; y++)
    for (int x = 1; x < MAP_W - 1; x++) setTile(x, y, T_FLOOR);
  player.x = player.y = 15;
  game.floor.stairsX = game.floor.stairsY = 1;
}

// Screen's fast drawing against the plain pixel-by-pixel way, at random
// positions including partly and fully off screen.
static void testScreen() {
  uint8_t before[1024], fast[1024], bmp[8];
  long wrong = 0;
  for (int n = 0; n < 60000; n++) {
    for (int i = 0; i < 1024; i++) before[i] = rand();
    memcpy(Arduboy2::sBuffer, before, 1024);
    int16_t x = rand() % 180 - 25, y = rand() % 100 - 18;
    uint8_t w = rand() % 140, h = rand() % 80, mode = n % 5;
    for (int i = 0; i < 8; i++) bmp[i] = rand();
    if (mode < 3) arduboy.tile(x, y, bmp, mode);
    else if (mode == 3) arduboy.fillRect(x, y, w, h, n & 8 ? WHITE : BLACK);
    else { arduboy.setCursor(x, y); arduboy.write('A' + n % 26); }
    memcpy(fast, Arduboy2::sBuffer, 1024);

    memcpy(Arduboy2::sBuffer, before, 1024);
    if (mode < 3) {
      for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++) {
          bool on = bmp[i] & (1 << j);
          if (mode == BLEND_INVERT) on = !on;
          if (on || mode != BLEND_OVER) Arduboy2::drawPixel(x + i, y + j, on);
        }
    } else if (mode == 3) {
      Arduboy2::fillRect(x, y, w, h, n & 8 ? WHITE : BLACK);
    } else {
      arduboy.setCursor(x, y);
      arduboy.Arduboy2::write('A' + n % 26);
    }
    if (memcmp(fast, Arduboy2::sBuffer, 1024)) wrong++;
  }
  EXPECT(!wrong, "fast drawing matches pixel-by-pixel drawing");
}

// Bugs found in the code review, each kept fixed by a check.
static void testReviewFixes() {
  // A button that goes down just after the poll counts once, next frame.
  openFloor();
  repeatTimer = 1;
  mockMidFrame = RIGHT_BUTTON;
  frame(0);
  frame(RIGHT_BUTTON);
  frame(0);
  EXPECT(player.x == 16, "one press just after the poll moves one tile");

  // Hurt by your own bomb: the LED shows red, not the explosion's orange.
  openFloor();
  press(A_BUTTON);
  for (int i = 0; i < 3; i++) press(B_BUTTON);
  EXPECT(player.hp == MAX_HP - 1, "own bomb hurts");
  frame(0);
  EXPECT(ledIs(255, 0, 0), "red LED when a bomb hurts you");

  // The hunter banner and the pickup toast don't follow you downstairs.
  openFloor();
  fbHunter();
  fbPickup(U_WIDE);
  game.floor.stairsX = 16;
  game.floor.stairsY = 15;
  press(RIGHT_BUTTON);
  uint8_t type;
  EXPECT(state == ST_INTRO && game.depth == 2, "went downstairs");
  EXPECT(!fbBanner() && !fbToast(type), "banner and toast end at the stairs");

  // The deepest floor is 255: the depth must not wrap to 0.
  openFloor();
  game.depth = 255;
  handleTurn(TURN_DESCEND);
  EXPECT(game.depth == 255, "depth stops at 255");

  // The red death light stays on for a moment.
  openFloor();
  player.hp = 1;
  press(A_BUTTON);
  for (int i = 0; i < 3; i++) press(B_BUTTON);
  EXPECT(state == ST_DEAD, "own bomb kills");
  for (int i = 0; i < 8; i++) frame(0);
  EXPECT(ledIs(255, 0, 0), "red LED on the death screen");
  for (int i = 0; i < 30; i++) frame(0);
  EXPECT(ledIs(0, 0, 0), "death LED goes off again");

  // With a suspended run, A on the MODE and SOUND rows must not replace it.
  for (uint8_t row = 1; row <= 3; row += 2) {
    openFloor();
    uint16_t runs = save.runs;
    state = ST_TITLE;           // as after switching off and on
    menu = row;
    frame(0);
    press(A_BUTTON);
    EXPECT(save.runs == runs, "A on MODE or SOUND keeps the suspended run");
  }

  // A and B together on CONTINUE resume the run; they must not also start one.
  {
    openFloor();
    uint16_t runs = save.runs;
    state = ST_TITLE;
    menu = ROW_START;
    frame(0);
    frame(A_BUTTON | B_BUTTON);
    EXPECT(state == ST_INTRO && save.runs == runs, "A+B on CONTINUE keeps the suspended run");
    frame(0);
  }

  // A damaged save is not offered.
  openFloor();
  player.hp = 200;
  runSaveWrite();
  EXPECT(!runSaveDepth(), "save with 200 hearts refused");
  player.hp = 3;
  player.upg[U_CAP] = 99;
  runSaveWrite();
  EXPECT(!runSaveDepth(), "save with 99 bombs refused");
  runSaveClear();
  state = ST_TITLE;
  menu = 0;
  frame(0);
}

int main() {
  srand(1);
  setup();
  seed = 0xBEEF;   // fixed seed so screenshots are repeatable

  for (int i = 0; i < 5; i++) frame(0);
  screenshot("title");

  press(DOWN_BUTTON);           // MODE row
  press(RIGHT_BUTTON);          // 1X -> 2X
  press(LEFT_BUTTON);           // back to 1X
  press(UP_BUTTON);
  press(A_BUTTON);              // START
  if (state != ST_INTRO) { printf("FAIL: did not start a run\n"); return 1; }
  frame(0);
  screenshot("intro");
  press(A_BUTTON);
  if (state != ST_PLAY) { printf("FAIL: not playing after intro\n"); return 1; }
  screenshot("play_start");

  // Drop a bomb, step away twice, wait: capture the explosion frame.
  press(A_BUTTON);
  if (playerBombsOnMap() != 1) { printf("FAIL: bomb not placed\n"); return 1; }
  screenshot("bomb_placed");
  int d = stepToStairs();
  press(DIR_BTN[d]);
  d = stepToStairs();
  press(DIR_BTN[d]);
  press(B_BUTTON);              // tap B: wait a turn -> explosion
  screenshot("explosion");
  for (int i = 0; i < 20; i++) frame(0);

  // Hold B to pause.
  for (int i = 0; i < HOLD_PAUSE + 2; i++) frame(B_BUTTON);
  if (state != ST_PAUSE) { printf("FAIL: hold B did not pause\n"); return 1; }
  screenshot("pause");
  frame(0);
  if (state != ST_PLAY) { printf("FAIL: release B did not resume\n"); return 1; }

  // Pickup toast (as if a Wide item was picked up).
  applyUpgrade(U_WIDE);
  fbPickup(U_WIDE);
  for (int i = 0; i < 12; i++) frame(0);
  screenshot("toast");

  // Save point: written at the floor start; survives until quit.
  if (runSaveDepth() != game.depth) { printf("FAIL: no save point for this floor\n"); return 1; }

  // Walk toward the stairs, bombing soft blocks on the way, until we have
  // gone down a couple of floors or died.
  int frames = 0, retreat = 0, savedMid = 0;
  uint8_t startDepth = game.depth;
  while (frames++ < 20000 && state != ST_DEAD && game.depth < startDepth + 2) {
    if (state == ST_INTRO) { press(A_BUTTON); continue; }
    if (state != ST_PLAY) { frame(0); continue; }
    if (!savedMid && game.turns > 25) { screenshot("exploring"); savedMid = 1; }
    if (retreat > 0) {
      retreat--;
      // Back off the way we came, then wait for the bomb.
      int back = -1;
      for (int k = 0; k < 4; k++) {
        int nx = player.x + DX[k], ny = player.y + DY[k];
        if (getTile(nx, ny) == T_FLOOR && bombAt(nx, ny) == NONE && enemyAt(nx, ny) == NONE &&
            trailAge(nx, ny) != NONE && trailAge(nx, ny) > 0) { back = k; break; }
      }
      if (retreat >= 2 && back >= 0) press(DIR_BTN[back]); else press(B_BUTTON);
      continue;
    }
    d = stepToStairs();
    if (d < 0) { press(B_BUTTON); continue; }
    int nx = player.x + DX[d], ny = player.y + DY[d];
    if (getTile(nx, ny) == T_SOFT && playerBombCount() == 0) {
      press(A_BUTTON);
      retreat = 4;
      continue;
    }
    if (bombAt(nx, ny) != NONE || getTile(nx, ny) == T_SOFT) { press(B_BUTTON); continue; }
    press(DIR_BTN[d]);
  }
  printf("bot reached depth %d (state %d) after %d sim steps, %d tones played\n",
         game.depth, state, frames, mockTones);
  if (game.depth < startDepth + 1 && state != ST_DEAD) { printf("FAIL: bot made no progress\n"); return 1; }
  if (state == ST_INTRO) { frame(0); screenshot("next_floor"); press(A_BUTTON); }
  screenshot("later");

  // Die on purpose: stand on bombs until HP runs out.
  for (int i = 0; i < 40 && state != ST_DEAD; i++) {
    if (state == ST_INTRO) { press(A_BUTTON); continue; }
    player.iframes = 0;
    press(A_BUTTON);
    for (int k = 0; k < 4 && state == ST_PLAY; k++) press(B_BUTTON);
  }
  if (state != ST_DEAD) { printf("FAIL: could not die\n"); return 1; }
  for (int i = 0; i < 5; i++) frame(0);
  screenshot("dead");
  for (int i = 0; i < 30; i++) frame(0);
  press(A_BUTTON);
  if (state != ST_TITLE) { printf("FAIL: A on death screen did not go to title\n"); return 1; }
  if (runSaveDepth()) { printf("FAIL: death kept the save point\n"); return 1; }

  // Start a run, then CONTINUE it from the title, then quit from pause.
  press(A_BUTTON);
  if (state != ST_INTRO || runSaveDepth() != 1) { printf("FAIL: new run has no save point\n"); return 1; }
  uint16_t runsBefore = save.runs;
  state = ST_TITLE; menu = 0;          // as after switching off and on
  frame(0);
  press(A_BUTTON);
  if (state != ST_INTRO || save.runs != runsBefore) { printf("FAIL: CONTINUE\n"); return 1; }
  press(A_BUTTON);
  for (int i = 0; i < HOLD_PAUSE + 2; i++) frame(B_BUTTON);
  for (int i = 0; i < 5; i++) frame(A_BUTTON | B_BUTTON);
  frame(0);
  if (state != ST_TITLE || runSaveDepth()) { printf("FAIL: quit (state %d, save %d)\n", state, runSaveDepth()); return 1; }
  printf("best depth saved: %d, runs %d\n", save.best[1], save.runs);
  testReviewFixes();
  testScreen();
  if (failures) { printf("SIM: %d FAILED\n", failures); return 1; }
  printf("SIM PASSED\n");
  return 0;
}
