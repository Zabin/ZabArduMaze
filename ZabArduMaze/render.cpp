// Drawing: map viewport with fog of war, entities and the HUD.
#include "render.h"
#include "screen.h"
#include "world.h"
#include "feedback.h"
#include "sprites.h"
#include "logo.h"

#define VIEW_W 16
#define VIEW_H 7   // 7 rows of map, the 8th row of the screen is the HUD
#define HUD_Y 57

// ---------------------------------------------------------------- names

// Prints entry n of a list of names in flash, each ending in a 0 byte.
static void printName(const char* list, uint8_t n) {
  while (n) if (!pgm_read_byte(list++)) n--;
  arduboy.print((const __FlashStringHelper*)list);
}

static void printUpgradeName(uint8_t u) {
  static const char NAMES[] PROGMEM = "\0" "BOMBS\0" "WIDE\0" "SPREAD\0" "PIERCE\0"
      "CLUSTER\0" "REMOTE\0" "KICK\0" "HEART +1\0" "SHIELD\0" "TORCH";
  printName(NAMES, u);
}

void printModifier(uint8_t m) {
  static const char NAMES[] PROGMEM = "\0" "DARK\0" "BRITTLE\0" "CROWDED\0" "QUIET";
  printName(NAMES, m);
}

void printMode(uint8_t difficulty) {
  if (!difficulty) {
    arduboy.print(F("FREE"));
  } else {
    arduboy.print(difficulty);
    arduboy.print('X');
  }
}

void printHex4(uint16_t v) {
  for (int8_t s = 12; s >= 0; s -= 4) {
    uint8_t n = (v >> s) & 0xF;
    arduboy.print((char)(n < 10 ? '0' + n : 'A' + n - 10));
  }
}

// ---------------------------------------------------------------- play

// What part of the map is on screen, and the shake offset in pixels.
static int8_t camX, camY, shakeX, shakeY;

static int8_t clampCamera(int8_t c, int8_t most) { return c < 0 ? 0 : c > most ? most : c; }

static void updateCamera() {
  camX = clampCamera(player.x - VIEW_W / 2, MAP_W - VIEW_W);
  camY = clampCamera(player.y - VIEW_H / 2, MAP_H - VIEW_H);
  shakeX = fbShakeX();
  shakeY = fbShakeY();
}

// Draws a sprite on map tile (x, y) if that tile is on screen and lit.
static void entity(uint8_t x, uint8_t y, const uint8_t* bmp, uint8_t blend = BLEND_SOLID) {
  uint8_t tx = x - camX, ty = y - camY;   // off the left or top wraps to a big number
  if (tx >= VIEW_W || ty >= VIEW_H || !isVisible(x, y)) return;
  arduboy.tile(tx * 8 + shakeX, ty * 8 + shakeY, bmp, blend);
}

static const uint8_t* spriteFrom(const uint8_t* const* table, uint8_t i) {
  return (const uint8_t*)pgm_read_ptr(&table[i]);
}

// Two-frame actors: frame 2 every other 16 frames (about 4 Hz at 60 fps),
// offset by position so a group of enemies doesn't move in lockstep.
static bool altFrame(uint8_t x, uint8_t y) {
  return ((arduboy.frameCount >> 4) + x + y) & 1;
}

// Walls, crates, floor and stairs. Tiles seen earlier but not lit now are
// drawn dithered from memory; tiles never seen stay black.
static void drawTiles() {
  for (uint8_t ty = 0; ty < VIEW_H; ty++) {
    for (uint8_t tx = 0; tx < VIEW_W; tx++) {
      uint8_t x = camX + tx, y = camY + ty;
      bool lit = isVisible(x, y);
      if (!lit && !getSeen(x, y)) continue;
      int16_t sx = tx * 8 + shakeX, sy = ty * 8 + shakeY;
      switch (getTile(x, y)) {
        case T_HARD: arduboy.tile(sx, sy, lit ? SPR_WALL : SPR_WALL_DIM, BLEND_OVER); break;
        case T_SOFT: arduboy.tile(sx, sy, lit ? SPR_SOFT : SPR_SOFT_DIM, BLEND_OVER); break;
        default:     if (lit) arduboy.drawPixel(sx + 3, sy + 4, WHITE); break;
      }
      if (x == game.floor.stairsX && y == game.floor.stairsY)
        arduboy.tile(sx, sy, SPR_STAIRS, BLEND_OVER);
    }
  }
}

// Things on the map, each kind on top of the one before.
static void drawEntities() {
  bool blink = arduboy.frameCount & 8;

  for (uint8_t i = 0; i < MAX_ITEMS; i++) {
    const Item& it = items[i];
    if (it.type) entity(it.x, it.y, spriteFrom(ITEM_SPRITES, it.type));
  }

  for (uint8_t i = 0; i < MAX_BOMBS; i++) {
    const Bomb& b = bombs[i];
    if (!(b.flags & BF_ACTIVE) || (b.fuse <= 1 && blink)) continue;   // about to go off: blinks
    entity(b.x, b.y, (b.flags & BF_SMALL) ? SPR_BOMB_SMALL
                     : altFrame(b.x, b.y) ? SPR_BOMB_2 : SPR_BOMB);
  }

  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || (e.stun && blink)) continue;
    // The hunter is a ghost: it flickers out one frame in four. (Drawing it
    // see-through was tried, but over a wall it became an unreadable blob.)
    if (e.type == E_HUNTER && !(arduboy.frameCount & 3)) continue;
    entity(e.x, e.y, spriteFrom(altFrame(e.x, e.y) ? ENEMY_SPRITES_2 : ENEMY_SPRITES, e.type),
           (e.flags & EF_TOUGH) ? BLEND_INVERT : BLEND_SOLID);
  }

  if (fbBlastVisible()) {
    const uint8_t* bmp = (arduboy.frameCount & 4) ? SPR_BLAST_2 : SPR_BLAST;
    for (uint8_t y = camY; y < camY + VIEW_H; y++)
      for (uint8_t x = camX; x < camX + VIEW_W; x++)
        if (blastAt(x, y)) entity(x, y, bmp);
  }

  // The player blinks when just hurt, and takes turns with a bomb underfoot.
  bool onBomb = bombAt(player.x, player.y) != NONE;
  if (!(player.iframes && blink) && !(onBomb && (arduboy.frameCount & 16)))
    entity(player.x, player.y, altFrame(0, 0) ? SPR_PLAYER_2 : SPR_PLAYER);
}

static void hudIcon(uint8_t x, const uint8_t* bmp) { arduboy.tile(x, HUD_Y - 1, bmp, BLEND_OVER); }

// An icon with a number after it.
static void hudCount(uint8_t x, const uint8_t* bmp, uint8_t n) {
  hudIcon(x, bmp);
  arduboy.setCursor(x + 8, HUD_Y);
  arduboy.print(n);
}

static void drawHud() {
  arduboy.printAt(0, HUD_Y, F("D"));
  arduboy.print(game.depth);

  for (uint8_t i = 0; i < player.hp; i++) arduboy.tile(24 + i * 7, HUD_Y, SPR_I_HEAL, BLEND_OVER);

  uint8_t x = 54;
  if (player.shield) { hudCount(x, SPR_I_SHIELD, player.shield); x += 16; }
  hudCount(x, SPR_BOMB_SMALL, 1 + player.upg[U_CAP] - playerBombCount());   // bombs left
  x += 16;
  if (player.upg[U_REMOTE]) { hudIcon(x, SPR_I_REMOTE); x += 9; }
  if (player.upg[U_KICK])   { hudIcon(x, SPR_I_KICK); x += 9; }
  if (player.torch)         hudIcon(x, SPR_I_TORCH);

  // Hunter coming: a blinking "!" at the right end.
  if (hunterWarning() && (arduboy.frameCount & 16)) arduboy.printAt(122, HUD_Y, F("!"));
}

// Pickup toast: slides down from the top, says what you got, slides away.
static void drawToast() {
  uint8_t type, left = fbToast(type);
  if (!left) return;
  int8_t y = 1;
  if (left > TOAST_FRAMES - 6) y -= (left - (TOAST_FRAMES - 6)) * 2;
  else if (left < 6) y -= (6 - left) * 2;
  arduboy.box(30, y, 68, 11);
  arduboy.setCursor(34, y + 2);
  printUpgradeName(type);
  if (type < U_HEAL || type == U_SHIELD) {   // the others have no level
    arduboy.print(' ');
    arduboy.print(type == U_SHIELD ? player.shield : player.upg[type]);
  }
}

void drawGame() {
  updateCamera();
  drawTiles();
  drawEntities();
  drawHud();
  drawToast();
  if (fbBanner()) {
    arduboy.box(16, 20, 96, 15);
    arduboy.printAt(20, 24, F("SOMETHING STIRS"));
  }
}

// ---------------------------------------------------------------- pause

// Floor map, 2 px per tile (62x62), from what the player has seen: walls
// solid, crates a dot, floor dark. The player blinks; the stairs are a
// hollow 4x4 box once seen. Reads the map directly, so no extra RAM.
static void drawMap() {
  const uint8_t X0 = 66, Y0 = 1;
  for (uint8_t y = 0; y < MAP_H; y++) {
    for (uint8_t x = 0; x < MAP_W; x++) {
      if (!getSeen(x, y)) continue;
      uint8_t t = getTile(x, y), px = X0 + x * 2, py = Y0 + y * 2;
      if (t == T_HARD) arduboy.fillRect(px, py, 2, 2, WHITE);
      else if (t == T_SOFT) arduboy.drawPixel(px, py, WHITE);
    }
  }
  if (getSeen(game.floor.stairsX, game.floor.stairsY))
    arduboy.drawRect(X0 + game.floor.stairsX * 2 - 1, Y0 + game.floor.stairsY * 2 - 1, 4, 4, WHITE);
  if (arduboy.frameCount & 8) arduboy.fillRect(X0 + player.x * 2, Y0 + player.y * 2, 2, 2, WHITE);
}

// Seed, floor and the upgrade loadout.
static void drawInfo() {
  arduboy.printAt(0, 0, F("SEED "));
  printHex4(game.runSeed);
  arduboy.print(F("  D"));
  arduboy.print(game.depth);
  arduboy.print(' ');
  printMode(game.difficulty);
  arduboy.printAt(0, 9, F("TURN "));
  arduboy.print(game.turns);
  arduboy.print(' ');
  printModifier(game.floor.modifier);

  uint8_t n = 0;   // two columns of upgrades
  for (uint8_t u = U_CAP; u <= U_KICK; u++) {
    if (!player.upg[u]) continue;
    arduboy.setCursor((n & 1) ? 66 : 0, 20 + (n >> 1) * 9);
    printUpgradeName(u);
    arduboy.print(' ');
    arduboy.print(player.upg[u]);
    n++;
  }
  if (!n) arduboy.printAt(0, 20, F("NO UPGRADES YET"));
  arduboy.printAt(0, 56, F("B:BACK A+B:QUIT \x19MAP"));   // \x19: down arrow
}

void drawPause(bool map) {
  if (!map) {
    drawInfo();
    return;
  }
  drawMap();
  arduboy.printAt(0, 0, F("D"));
  arduboy.print(game.depth);
  arduboy.printAt(0, 47, F("\x19INFO"));
  arduboy.printAt(0, 56, F("B:BACK"));
}

// ---------------------------------------------------------------- title

// Clock for the title's animations: 30 steps a second.
static uint16_t titleClock() { return arduboy.frameCount >> 1; }

// 0..n..0 as t goes 0..2n: for the backdrop's back-and-forth pan.
static uint16_t triangle(uint16_t t, uint16_t n) {
  t %= 2 * n;
  return t < n ? t : 2 * n - t;
}

// Title backdrop: the current map (the title seed's first floor), drawn dim,
// panning slowly, with a bat flapping across. Menu text has a black
// background, so it stays readable over it.
void drawTitleBackdrop() {
  uint16_t f = titleClock();
  uint16_t px = triangle(f / 3, MAP_W * 8 - WIDTH);
  uint16_t py = triangle(f / 4, MAP_H * 8 - HEIGHT);
  uint8_t mx = px >> 3, my = py >> 3;
  for (uint8_t ty = 0; ty <= HEIGHT / 8; ty++) {
    for (uint8_t tx = 0; tx <= WIDTH / 8; tx++) {
      uint8_t x = mx + tx, y = my + ty;
      if (x >= MAP_W || y >= MAP_H) continue;
      int16_t sx = tx * 8 - (px & 7), sy = ty * 8 - (py & 7);
      uint8_t t = getTile(x, y);
      if (t == T_HARD) arduboy.tile(sx, sy, SPR_WALL_DIM, BLEND_OVER);
      else if (t == T_SOFT) arduboy.tile(sx, sy, SPR_SOFT_DIM, BLEND_OVER);
    }
  }
  int16_t bx = (int16_t)((f / 2) % 176) - 24;
  int8_t by = 28 + (int8_t)triangle(f / 3, 24);
  arduboy.tile(bx, by, (f & 8) ? SPR_WANDERER_2 : SPR_WANDERER, BLEND_SOLID);
}

// The logo on a black band (the backdrop showing inside the hollow letters
// was too busy; a 1-pixel halo didn't fix that), and a spark flickering on
// the end of the bomb's fuse.
void drawLogo() {
  arduboy.fillRect(0, 0, LOGO_W, LOGO_H + 1, BLACK);
  arduboy.drawBitmap(0, 0, LOGO, LOGO_W, LOGO_H, WHITE);
  // Spark: a plus and an x, taking turns.
  uint8_t sx = LOGO_SPARK_X, sy = LOGO_SPARK_Y;
  if (titleClock() & 4) {
    arduboy.drawPixel(sx, sy - 1, WHITE);
    arduboy.drawPixel(sx - 1, sy, WHITE);
    arduboy.drawPixel(sx + 1, sy, WHITE);
    arduboy.drawPixel(sx, sy + 1, WHITE);
  } else {
    arduboy.drawPixel(sx, sy, WHITE);
    arduboy.drawPixel(sx + 1, sy - 1, WHITE);
    arduboy.drawPixel(sx + 1, sy + 1, WHITE);
    arduboy.drawPixel(sx + 2, sy, WHITE);
  }
}
