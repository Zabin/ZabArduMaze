// Drawing: map viewport with fog of war, entities and the HUD.
#include <Arduboy2.h>
#include "render.h"
#include "world.h"
#include "feedback.h"
#include "sprites.h"
#include "logo.h"

extern Arduboy2 arduboy;

#define VIEW_W 16
#define VIEW_H 7   // 7 rows of map, the 8th row of the screen is the HUD

static void sprite(int8_t x, int8_t y, const uint8_t* bmp) {
  arduboy.drawBitmap(x, y, bmp, 8, 8, WHITE);
}

// Entities get a black backing so they read clearly over tiles.
static void entity(int8_t x, int8_t y, const uint8_t* bmp) {
  arduboy.fillRect(x, y, 8, 8, BLACK);
  sprite(x, y, bmp);
}

// Two-frame actors: frame 2 every other 16 frames (about 4 Hz at 60 fps),
// offset by position so a group of enemies doesn't move in lockstep.
static bool altFrame(uint8_t x, uint8_t y) {
  return ((arduboy.frameCount >> 4) + x + y) & 1;
}

static void printUpgradeName(uint8_t u);

void printHex4(uint16_t v) {
  for (int8_t s = 12; s >= 0; s -= 4) {
    uint8_t n = (v >> s) & 0xF;
    arduboy.print((char)(n < 10 ? '0' + n : 'A' + n - 10));
  }
}

static void drawHud() {
  arduboy.setCursor(0, 57);
  arduboy.print('D');
  arduboy.print(game.depth);

  for (uint8_t i = 0; i < player.hp; i++) sprite(24 + i * 7, 57, SPR_I_HEAL);

  uint8_t x = 54;
  if (player.shield) {
    sprite(x, 56, SPR_I_SHIELD);
    arduboy.setCursor(x + 8, 57);
    arduboy.print(player.shield);
    x += 16;
  }

  sprite(x, 56, SPR_BOMB_SMALL);
  arduboy.setCursor(x + 8, 57);
  arduboy.print(1 + player.upg[U_CAP] - playerBombCount());
  x += 16;

  if (player.upg[U_REMOTE]) { sprite(x, 56, SPR_I_REMOTE); x += 9; }
  if (player.upg[U_KICK])   { sprite(x, 56, SPR_I_KICK); x += 9; }
  if (player.torch)         { sprite(x, 56, SPR_I_TORCH); }

  // Hunter coming: a blinking "!" at the right end.
  if (hunterWarning() && (arduboy.frameCount & 16)) {
    arduboy.setCursor(122, 57);
    arduboy.print('!');
  }
}

void drawGame() {
  int8_t ox = fbShakeX(), oy = fbShakeY();
  int8_t camX = player.x - VIEW_W / 2;
  int8_t camY = player.y - VIEW_H / 2;
  if (camX < 0) camX = 0;
  if (camY < 0) camY = 0;
  if (camX > MAP_W - VIEW_W) camX = MAP_W - VIEW_W;
  if (camY > MAP_H - VIEW_H) camY = MAP_H - VIEW_H;

  bool blink = arduboy.frameCount & 8;
  bool showBlast = fbBlastVisible();

  for (uint8_t ty = 0; ty < VIEW_H; ty++) {
    for (uint8_t tx = 0; tx < VIEW_W; tx++) {
      uint8_t x = camX + tx, y = camY + ty;
      int8_t sx = tx * 8 + ox, sy = ty * 8 + oy;
      bool vis = isVisible(x, y);
      if (!vis && !getSeen(x, y)) continue;   // never seen: stays black

      // Seen-but-not-lit tiles are drawn dithered from memory.
      switch (getTile(x, y)) {
        case T_HARD:  sprite(sx, sy, vis ? SPR_WALL : SPR_WALL_DIM); break;
        case T_SOFT:  sprite(sx, sy, vis ? SPR_SOFT : SPR_SOFT_DIM); break;
        default:
          if (vis) arduboy.drawPixel(sx + 3, sy + 4, WHITE);   // lit floor
          break;
      }
      if (x == game.floor.stairsX && y == game.floor.stairsY) sprite(sx, sy, SPR_STAIRS);
      if (!vis) continue;

      uint8_t it = itemAt(x, y);
      if (it != NONE) entity(sx, sy, (const uint8_t*)pgm_read_ptr(&ITEM_SPRITES[items[it].type]));

      uint8_t b = bombAt(x, y);
      bool alt = altFrame(x, y);
      if (b != NONE && !(bombs[b].fuse <= 1 && blink))
        entity(sx, sy, (bombs[b].flags & BF_SMALL) ? SPR_BOMB_SMALL : alt ? SPR_BOMB_2 : SPR_BOMB);

      uint8_t e = enemyAt(x, y);
      if (e != NONE && !(enemies[e].stun && blink)) {
        const uint8_t* bmp = (const uint8_t*)pgm_read_ptr(
            alt ? &ENEMY_SPRITES_2[enemies[e].type] : &ENEMY_SPRITES[enemies[e].type]);
        // The hunter is a ghost: it flickers out one frame in four. (No
        // backing was tried, but over a wall it became an unreadable blob.)
        if (enemies[e].flags & EF_TOUGH) {
          // Tough enemies (one extra HP) are drawn inverted.
          arduboy.fillRect(sx, sy, 8, 8, WHITE);
          arduboy.drawBitmap(sx, sy, bmp, 8, 8, BLACK);
        } else if (enemies[e].type != E_HUNTER || (arduboy.frameCount & 3)) {
          entity(sx, sy, bmp);
        }
      }

      if (showBlast && blastAt(x, y)) entity(sx, sy, (arduboy.frameCount & 4) ? SPR_BLAST_2 : SPR_BLAST);
    }
  }

  // Standing on a bomb: alternate between the bomb and the player.
  bool onBomb = bombAt(player.x, player.y) != NONE;
  if (!(player.iframes && blink) && !(onBomb && (arduboy.frameCount & 16)))
    entity((player.x - camX) * 8 + ox, (player.y - camY) * 8 + oy,
           altFrame(0, 0) ? SPR_PLAYER_2 : SPR_PLAYER);

  drawHud();

  // Pickup toast: slides down from the top, says what you got, slides away.
  uint8_t type, t = fbToast(type);
  if (t) {
    int8_t y = 1;
    if (t > TOAST_FRAMES - 6) y -= (t - (TOAST_FRAMES - 6)) * 2;
    else if (t < 6) y -= (6 - t) * 2;
    arduboy.fillRect(30, y, 68, 11, BLACK);
    arduboy.drawRect(30, y, 68, 11, WHITE);
    arduboy.setCursor(34, y + 2);
    printUpgradeName(type);
    if (type < U_HEAL || type == U_SHIELD) {
      arduboy.print(' ');
      arduboy.print(type == U_SHIELD ? player.shield : player.upg[type]);
    }
  }

  if (fbBanner()) {
    arduboy.fillRect(16, 20, 96, 15, BLACK);
    arduboy.drawRect(16, 20, 96, 15, WHITE);
    arduboy.setCursor(20, 24);
    arduboy.print(F("SOMETHING STIRS"));
  }
}

static void printUpgradeName(uint8_t u) {
  switch (u) {
    case U_CAP:     arduboy.print(F("BOMBS")); break;
    case U_WIDE:    arduboy.print(F("WIDE")); break;
    case U_SPREAD:  arduboy.print(F("SPREAD")); break;
    case U_PIERCE:  arduboy.print(F("PIERCE")); break;
    case U_CLUSTER: arduboy.print(F("CLUSTER")); break;
    case U_REMOTE:  arduboy.print(F("REMOTE")); break;
    case U_KICK:    arduboy.print(F("KICK")); break;
    case U_HEAL:    arduboy.print(F("HEART +1")); break;
    case U_SHIELD:  arduboy.print(F("SHIELD")); break;
    case U_TORCH:   arduboy.print(F("TORCH")); break;
  }
}

void printModifier(uint8_t m) {
  switch (m) {
    case MOD_DARK:    arduboy.print(F("DARK")); break;
    case MOD_BRITTLE: arduboy.print(F("BRITTLE")); break;
    case MOD_CROWDED: arduboy.print(F("CROWDED")); break;
    case MOD_QUIET:   arduboy.print(F("QUIET")); break;
  }
}

void printMode(uint8_t difficulty) {
  if (difficulty == 0) arduboy.print(F("FREE"));
  else { arduboy.print(difficulty); arduboy.print('X'); }
}

// Pause screen: seed, floor and the upgrade loadout.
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

void drawPause(bool map) {
  if (map) {
    drawMap();
    arduboy.setCursor(0, 0);
    arduboy.print('D');
    arduboy.print(game.depth);
    arduboy.setCursor(0, 47);
    arduboy.print(F("\x19INFO"));
    arduboy.setCursor(0, 56);
    arduboy.print(F("B:BACK"));
    return;
  }
  arduboy.setCursor(0, 0);
  arduboy.print(F("SEED "));
  printHex4(game.runSeed);
  arduboy.print(F("  D"));
  arduboy.print(game.depth);
  arduboy.print(' ');
  printMode(game.difficulty);
  arduboy.setCursor(0, 9);
  arduboy.print(F("TURN "));
  arduboy.print(game.turns);
  arduboy.print(' ');
  printModifier(game.floor.modifier);

  uint8_t row = 0;
  for (uint8_t u = U_CAP; u <= U_KICK; u++) {
    if (!player.upg[u]) continue;
    arduboy.setCursor((row & 1) ? 66 : 0, 20 + (row >> 1) * 9);
    printUpgradeName(u);
    arduboy.print(' ');
    arduboy.print(player.upg[u]);
    row++;
  }
  if (!row) {
    arduboy.setCursor(0, 20);
    arduboy.print(F("NO UPGRADES YET"));
  }
  arduboy.setCursor(0, 56);
  arduboy.print(F("B:BACK A+B:QUIT \x19MAP"));   // \x19: down arrow
}

// ---------------------------------------------------------------- title

// 0..n..0 as t goes 0..2n: for the backdrop's back-and-forth pan.
static uint16_t triangle(uint16_t t, uint16_t n) {
  t %= 2 * n;
  return t < n ? t : 2 * n - t;
}

// Title backdrop: the current map (the title seed's first floor), drawn dim,
// panning slowly, with a bat flapping across. Menu text has a black
// background, so it stays readable over it.
void drawTitleBackdrop() {
  uint16_t f = arduboy.frameCount;
  uint16_t px = triangle(f / 3, MAP_W * 8 - WIDTH);
  uint16_t py = triangle(f / 4, MAP_H * 8 - HEIGHT);
  uint8_t mx = px >> 3, my = py >> 3;
  for (uint8_t ty = 0; ty <= HEIGHT / 8; ty++) {
    for (uint8_t tx = 0; tx <= WIDTH / 8; tx++) {
      uint8_t x = mx + tx, y = my + ty;
      if (x >= MAP_W || y >= MAP_H) continue;
      int16_t sx = tx * 8 - (px & 7), sy = ty * 8 - (py & 7);
      uint8_t t = getTile(x, y);
      if (t == T_HARD) arduboy.drawBitmap(sx, sy, SPR_WALL_DIM, 8, 8, WHITE);
      else if (t == T_SOFT) arduboy.drawBitmap(sx, sy, SPR_SOFT_DIM, 8, 8, WHITE);
    }
  }
  int16_t bx = (int16_t)((f / 2) % 176) - 24;
  int8_t by = 28 + (int8_t)triangle(f / 3, 24);
  arduboy.fillRect(bx, by, 8, 8, BLACK);
  arduboy.drawBitmap(bx, by, (f & 8) ? SPR_WANDERER_2 : SPR_WANDERER, 8, 8, WHITE);
}

// The logo on a black band (the backdrop showing inside the hollow letters
// was too busy; a 1-pixel halo didn't fix that), and a spark flickering on
// the end of the bomb's fuse.
void drawLogo() {
  arduboy.fillRect(0, 0, LOGO_W, LOGO_H + 1, BLACK);
  arduboy.drawBitmap(0, 0, LOGO, LOGO_W, LOGO_H, WHITE);
  // Spark: a plus and an x, alternating every 4 frames.
  uint8_t sx = LOGO_SPARK_X, sy = LOGO_SPARK_Y;
  if (arduboy.frameCount & 4) {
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
