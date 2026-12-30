/* Defender - marching alien fleet, crumbling shields, saucers, divers and
 * a wave-5 mothership. Inspired by Space Invaders (1978).
 *
 *   joystick left/right  move cannon       fire  shoot
 *
 * Hits in a row raise the score multiplier (up to x8), and every tenth loads
 * a lance that takes a whole column. Watch for saucers that stop to charge a
 * death ray, and lone divers breaking formation. */

#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbgame.h"

#include <string.h>

#define SLOT_CANNON 0
#define SLOT_SHOT   1
#define SLOT_BOMB0  2
#define SLOT_BOMB1  3
#define SLOT_SAUCER 4
#define SLOT_DIVER  5
#define SLOT_BOSS   6
#define SLOT_RAY    7

#define MAX_ROWS    6
#define MAX_COLS    10
#define MAX_BOMBS   4
#define UFO_BOMB    4
#define NBOMBS      5

/* logical playfield: 480x480, stored in 1/16 logical pixels (0..7680) */
#define FIELD_W   480
#define FIELD_H   480
#define ALIEN_W   36
#define ALIEN_H   28
#define ALIEN_DX  41
#define ALIEN_DY  36
#define UFO_W     36
#define UFO_H     20
#define UFO_Y     8
#define BOSS_W    94
#define BOSS_H    52
#define BOSS_Y    46
#define SHIELD_X0 84
#define SHIELD_DX 88
#define SHIELD_Y  400
#define SHIELD_SZ 12
#define SHIELD_CY 19 /* on the screen */

/* game states */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_WIN, ST_OVER };
/* saucer modes */
enum { UFO_OFF, UFO_FLY, UFO_TRACK, UFO_CHARGE, UFO_FIRE };

static unsigned char state;
static unsigned char grid[MAX_ROWS][MAX_COLS];
static unsigned char row_kind[MAX_ROWS];
static unsigned char arows, acols, falive;
static int fx, fy;       /* formation top-left in logical px */
static signed char fdir; /* +1 right, -1 left */
static unsigned char fdrop_next, fanim, fbeat;
static unsigned int march_ms, march_target;

static unsigned char shield[4][3][4];

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
/* 16ths of a pixel a frame */
unsigned char cannon_speed = 64;
unsigned char shot_speed = 134;

/* cannon: logical x in 1/16 px (0 .. (480-36)*16), vx in 1/16 px/frame */
static int px, pvx;
static unsigned int still_t; /* since it last moved */
static unsigned char grace_t, dead_t;

/* player shot: logical 1/16 px */
static int shotx, shoty;
static unsigned char shot_on;
static unsigned char lance, /* loaded: the next shot goes through a column */
  lancing;                  /* 1 and what it has hit; 0: an ordinary shot */

/* enemy bombs (0..3 alien/boss, 4 saucer): logical 1/16 px */
static int bx[NBOMBS], by[NBOMBS];
static unsigned char bon[NBOMBS];
static unsigned int bomb_t;
static unsigned char bomb_spd_px; /* logical px/sec */
static unsigned char bomb_step;   /* 1/16 logical px/frame */

/* saucer + death ray */
static int ux; /* 1/16 logical px */
static signed char udir;
static unsigned char ustate, ray_used;
static unsigned int utimer, ubomb_t;

/* lone diver */
static unsigned int dive_t;
static unsigned char dpick_on, dpick_r, dpick_c, dpick_t;
static int dx, dy; /* 1/16 logical px */
static unsigned char don, dkind;

/* mothership boss */
static int bossx; /* 1/16 logical px */
static signed char bossdir;
static unsigned char boss_on, boss_done, bosshp, boss_phase;
static unsigned int boss_fire_t;

/* score is stored in tens (score10 * 10 = points) */
static unsigned int score10, best10, next_life;
static unsigned char lives, wave, streak;
static unsigned char cheer_t; /* the extra cannon is called out so long yet */

static int to_sx(int fp) {
  int x = fp >> 4;
  if (x < 0) return -(((-x) * 43) >> 6);
  return (int)(((unsigned int)x * 43u) >> 6);
}

static int to_sy(int fp) {
  int y = fp >> 4;
  if (y < 0) return 8;
  return 8 + (int)(((unsigned int)y * 94u) >> 8);
}

static unsigned char streak_mult(void) {
  return streak >= 21 ? 8 : 1 + streak / 3;
}

static void hud(void) {
  unsigned char m = streak_mult();
  bb_purse(score10);
  if (cheer_t) {
    bb_text(14, 0, "EXTRA CANNON", BB_LIGHTGREEN);
  } else {
    bb_text(14, 0, "WAVE        ", BB_GREY);
    bb_score(19, 0, wave, 0, BB_LIGHTGREY);
  }
  bb_hearts(35, lives, 0, 4, BB_RED);
  bb_text(8, 24,
          lance ? "LANCE READY! PICK A COLUMN" : "   IN A ROW               ",
          BB_YELLOW);
  if (lance) return;
  bb_num(8, 24, streak, 2, BB_YELLOW);
  if (streak < 10) bb_set_tile(8, 24, 32);
  bb_text(21, 24, "X", BB_LIGHTGREEN);
  bb_num(22, 24, m, 1, BB_LIGHTGREEN);
  if (m < 8) {
    bb_num(25, 24, 3 - streak % 3, 1, BB_WHITE);
    bb_text(27, 24, "FOR X", BB_YELLOW);
    bb_num(32, 24, m + 1, 1, BB_LIGHTGREEN);
  } else {
    bb_text(25, 24, "MAX MULT", BB_LIGHTGREEN);
  }
}

static void add_score(unsigned int pts10) {
  score10 += pts10;
  while (score10 >= next_life) {
    ++lives;
    next_life += 1000;
    cheer_t = 100;
  }
  hud();
}

static unsigned int march_interval_ms(void) {
  unsigned int ms = 520 * falive / ((unsigned int)arows * acols) *
                    (wave >= 5 ? 72 : 107 - wave * 7) / 100;
  return ms < 65 ? 65 : ms;
}

static int march_drop_px(void) {
  return wave >= 4 ? 16 : 8 + wave * 2;
}

/* ── the fleet on the screen ───────────────────────────────────────────────
 * Invaders are tiles, two rows of them each, made as the fleet goes from the pictures in the tile set: a kind takes 14,
 * which are the picture as it is (columns 0, 2 ...) and four pixels on (columns 1, 3 ...), for columns 28 pixels
 * apart, both moved down to where the fleet has sunk to. There are two sets, so that the next step's is made while this
 * one's shows. A step then moves a row of invaders a frame, the lowest first. */
#define LIVE     160 /* the first of the tiles made here */
#define KIND_SET 14
#define SET_SIZE 42

/* The stage with no invaders on it, but with what is left of the shields. */
static unsigned char back[25][40], back_col[25][40];
static unsigned char under[2][40]; /* and what is behind those */
static const unsigned char shield_cx[4] = {7, 14, 22, 29};

static const unsigned char col_cell[MAX_COLS] = {0,  3,  7,  10, 14,
                                                 17, 21, 24, 28, 31};
static signed char fleet_cx; /* the cell of the first column, */
static unsigned char fleet_cy,
  fleet_sub;                         /* the first row's, and pixels below */
static unsigned char burst_t;        /* frames an invader's burst still shows */
static signed char row_cx[MAX_ROWS]; /* where each row is drawn */
static unsigned char row_cy[MAX_ROWS];
static unsigned char set, set_made; /* the set that shows; kinds of the other */
static unsigned char rows_left;     /* rows that this step has yet to move */

/* Where a fleet at fx, y is on the screen: the middle of it is where it should be, the rest a pixel or two off. */
static void place_fleet(int y) {
  int at = to_sx((fx + (int)acols * (ALIEN_DX / 2)) << 4) - (int)acols * 14;
  fleet_cx = (signed char)((at + 9) >> 3) - 1;
  at = to_sy((y + (int)arows * (ALIEN_DY / 2)) << 4) - (int)arows * 8;
  if (at < 8) at = 8;
  if ((at & 7) > 5) at += at & 1 ? 1 : -1; /* 11 of a slot's 16 lines */
  fleet_cy = at >> 3;
  fleet_sub = (unsigned char)at & 7;
}

/* Make kind k's 14 tiles of the set that does not show. */
static void make_kind(unsigned char k, unsigned char anim, unsigned char down) {
  const unsigned char *from =
    bb_tile_picture(TILE_SQUID + k * 12 + (anim ? 6 : 0));
  unsigned char *to = (unsigned char *)bb_tile_picture(
                  LIVE + (set ? 0 : SET_SIZE) + k * KIND_SET),
                *on;
  unsigned char y, a, b, c;
  memset(to, 0, KIND_SET * 8);
  to += down;
  for (y = 0; y < 11; ++y) {
    if (y == 8) from += 16; /* its lower three tiles */
    if (y + down == 8) to += 16;
    a = from[0];
    b = from[8];
    c = from[16];
    to[0] = a;
    to[8] = b;
    to[16] = c;
    on = to + (y + down < 8 ? 48 : 56); /* four tiles a row here, not three */
    on[0] = a >> 4;
    on[8] = (unsigned char)(a << 4) | (b >> 4);
    on[16] = (unsigned char)(b << 4) | (c >> 4);
    on[24] = c << 4;
    ++from;
    ++to;
  }
}

static void restore_line(unsigned char cy) {
  unsigned int at = (unsigned int)cy * 40;
  memcpy(BB_SCREEN + at, back[cy], 40);
  memcpy(BB_COLOR + at, back_col[cy], 40);
}

/* A row of invaders is made here, line by line with its colours, and copied to the screen in one go. There is room for
 * one that is partly past the screen's edges. */
#define EDGE 4
static unsigned char line0[48], line1[48], ink0[48], ink1[48];

/* The stage again where an invader was. */
static void clear_alien(unsigned char r, unsigned char c) {
  unsigned char i = c & 1 ? 4 : 3, cy = row_cy[r];
  signed char cx = row_cx[r] + (signed char)col_cell[c];
  for (; i; --i, ++cx) {
    if (cx < 0 || cx > 39) continue;
    bb_set_tile_col(cx, cy, back[cy][cx], back_col[cy][cx]);
    bb_set_tile_col(cx, cy + 1, back[cy + 1][cx], back_col[cy + 1][cx]);
  }
}

/* Move row r to where the fleet is now. Returns how many invaders it has. */
static unsigned char move_row(unsigned char r) {
  static unsigned char c, n, t, x, color, up, wide, end;
  static const unsigned char *there;
  unsigned char was = row_cy[r], cy = fleet_cy + r * 2;
  unsigned int at;
  there = grid[r];
  for (c = n = 0; c < acols; ++c) n += there[c];
  if (!n) return 0;
  if (cy > 21) cy = 21;
  row_cy[r] = cy;
  row_cx[r] = fleet_cx;
  memcpy(line0 + EDGE, back[cy], 40);
  memcpy(line1 + EDGE, back[cy + 1], 40);
  memcpy(ink0 + EDGE, back_col[cy], 40);
  memcpy(ink1 + EDGE, back_col[cy + 1], 40);
  color = bb_tile_color[TILE_SQUID + row_kind[r] * 12];
  t = LIVE + (set ? SET_SIZE : 0) + row_kind[r] * KIND_SET;
  for (c = 0; c < acols; ++c) {
    if (!there[c]) continue;
    x = EDGE + fleet_cx + col_cell[c];
    wide = c & 1 ? 4 : 3;
    for (up = c & 1 ? t + 6 : t, end = x + wide; x < end; ++x, ++up) {
      line0[x] = up;
      line1[x] = up + wide;
      ink0[x] = ink1[x] = color;
    }
  }
  at = (unsigned int)cy * 40;
  memcpy(BB_COLOR + at, ink0 + EDGE, 40);
  memcpy(BB_SCREEN + at, line0 + EDGE, 40);
  memcpy(BB_COLOR + at + 40, ink1 + EDGE, 40);
  memcpy(BB_SCREEN + at + 40, line1 + EDGE, 40);
  if (was != cy) restore_line(was);
  return n;
}

/* A frame of the fleet's step: about a row's worth of invaders, or a kind of the next step's tiles. */
static void show_fleet(void) {
  unsigned char n = 0;
  if (rows_left) {
    while (rows_left && n < 6) n += move_row(--rows_left);
    return;
  }
  if (set_made == 3) return;
  place_fleet(fdrop_next ? fy + march_drop_px() : fy);
  make_kind(set_made++, fdrop_next ? fanim : !fanim, fleet_sub);
}

static unsigned char alive_in(unsigned char c) {
  unsigned char r, n = 0;
  for (r = 0; r < arows; ++r) n |= grid[r][c];
  return n;
}

/* The other set shows from here on, row by row. The fleet steps a little past the edge before it turns, but it is drawn
 * no further out than its outer invaders are whole on the screen. */
static void turn_fleet(void) {
  unsigned char c;
  signed char most;
  set ^= 1;
  set_made = 0;
  place_fleet(fy);
  rows_left = arows;
  if (!falive) return;
  for (c = 0; !alive_in(c); ++c);
  most = -(signed char)col_cell[c];
  if (fleet_cx < most) fleet_cx = most;
  for (c = acols - 1; !alive_in(c); --c);
  most = 37 - (c & 1) - (signed char)col_cell[c];
  if (fleet_cx > most) fleet_cx = most;
}

/* The whole fleet at once, for a new wave. */
static void draw_fleet(void) {
  unsigned char k;
  place_fleet(fy);
  for (k = 0; k < 3; ++k) make_kind(k, fanim, fleet_sub);
  turn_fleet();
  memset(row_cx, fleet_cx, sizeof row_cx);
  for (k = 0; k < arows; ++k) row_cy[k] = fleet_cy + k * 2;
  while (rows_left) move_row(--rows_left);
}

/* Invader r, c is gone, in a burst if it was shot. */
static void remove_alien(unsigned char r, unsigned char c, unsigned char bang) {
  grid[r][c] = 0;
  --falive;
  march_target = march_interval_ms();
  clear_alien(r, c);
  if (!bang || ustate == UFO_FIRE) return;
  bb_spr_size(SLOT_RAY, 0, 0);
  bb_spr(SLOT_RAY, SPR_BURST,
         ((int)row_cx[r] + col_cell[c]) * 8 + (c & 1 ? 4 : 0),
         row_cy[r] * 8 + fleet_sub);
  bb_spr_color(SLOT_RAY, bb_tile_color[TILE_SQUID + row_kind[r] * 12]);
  burst_t = 9;
}

/* Column c of shield s, three blocks in two cells. */
static void draw_shield(unsigned char s, unsigned char c) {
  unsigned char q = shield[s][0][c] | shield[s][1][c] << 1, i,
                x = shield_cx[s] + c, y = SHIELD_CY;
  for (i = 0; i < 2; ++i, ++y) {
    if (q) {
      back[y][x] = (i ? TILE_SHIELD_LOW : TILE_SHIELD_TOP) - 1 + q;
      back_col[y][x] = BB_GREEN;
    } else {
      back[y][x] = under[i][x];
      back_col[y][x] = bb_tile_color[under[i][x]];
    }
    bb_set_tile(x, y, back[y][x]);
    q = shield[s][1][c] | shield[s][2][c] << 1;
  }
}

static void draw_shields(void) {
  unsigned char s, c;
  for (s = 0; s < 4; ++s)
    for (c = 0; c < 4; ++c) draw_shield(s, c);
}

/* A CHILL crew takes a third longer about it. */
static unsigned int next_bomb_frames(void) {
  /* the soonest and the latest, in 1/100 s, and how much sooner each wave */
  static const unsigned char rate[5][4] = {{60, 4, 200, 15},
                                           {50, 3, 150, 12},
                                           {35, 2, 100, 8},
                                           {45, 3, 120, 10},
                                           {30, 2, 85, 7}};
  unsigned char lv = wave > 6 ? 5 : wave - 1, lo = 50, hi = 150;
  const unsigned char *of = rate[(wave - 1) % 5];
  if (lv) {
    lo = (of[0] - lv * of[1] + 1) >> 1;
    hi = (of[2] - lv * of[3]) >> 1;
  }
  lo += bb_rnd() % (hi - lo + 1);
  return bb_ai_level ? lo : lo + lo / 3u;
}

static unsigned int next_ufo_frames(void) {
  return (6 + bb_rnd() % 7) * 50;
}

static unsigned int next_dive_frames(void) {
  return (7 + bb_rnd() % 6) * 50;
}

static unsigned int boss_speed_px(void) {
  return 64 + 14 * (wave / 5);
}

static unsigned int boss_volley_frames(void) {
  unsigned char n = wave / 5;
  return n > 7 ? 21 : (115 - 9 * n) >> 1;
}

static int boss_y_px(void) {
  return BOSS_Y + ((int)bb_sin(boss_phase) * 26) / 127;
}

static void clear_bombs(void) {
  memset(bon, 0, sizeof bon);
  bb_spr_hide(SLOT_BOMB0);
  bb_spr_hide(SLOT_BOMB1);
}

/* Text, the night, the ground and text on it. */
static void set_bands(void) {
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, BB_BLACK, BB_BLACK, BB_BLUE, BB_PURPLE);
  bb_split_mc(2, 23, BB_BROWN, BB_BLACK, BB_BLUE, BB_PURPLE);
  bb_split_text(3, 24, BB_BROWN, BB_BLACK);
}

/* The five kinds of wave: a kind for each row, the columns, how fast bombs fall
 * and whether there are shields. The first two have a row less at first. */
static const struct {
  unsigned char kinds[MAX_ROWS], rows, cols, bombs, shields;
} waves[5] = {{{0, 1, 1, 2, 2}, 5, 10, 160, 1},
              {{0, 1, 1, 2, 2, 2}, 6, 10, 200, 1},
              {{0, 1, 2}, 3, 10, 180, 0},
              {{0, 0, 1, 2}, 4, 10, 220, 1},
              {{0, 0, 1, 1, 2, 2}, 6, 8, 200, 0}};

static void start_wave(void) {
  unsigned char th = (wave - 1) % 5, r;
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_STAGE);
  bb_splits_on(4);
  memcpy(back, BB_SCREEN, sizeof back);
  memcpy(back_col, BB_COLOR, sizeof back_col);
  memcpy(under, back[SHIELD_CY], sizeof under);
  bb_music(wave & 1 ? SONG_INVASION : SONG_OCCUPATION);

  memcpy(row_kind, waves[th].kinds, sizeof row_kind);
  arows = waves[th].rows - (wave < 3);
  acols = waves[th].cols;
  bomb_spd_px = wave == 1 ? 128 : waves[th].bombs;
  bomb_step = (bomb_spd_px * 8 + 12) / 25;
  falive = arows * acols;
  memset(grid, 0, sizeof grid);
  for (r = 0; r < arows; ++r) memset(grid[r], 1, acols);
  memset(shield, waves[th].shields, sizeof shield);

  fx = (FIELD_W + 5 - acols * ALIEN_DX) / 2;
  fy = 40;
  fdir = 1;
  march_ms = 0;
  march_target = march_interval_ms();
  px = ((FIELD_W - ALIEN_W) / 2) << 4;
  pvx = 0;
  still_t = ubomb_t = 0;
  fdrop_next = fanim = grace_t = shot_on = ustate = ray_used = 0;
  dpick_on = don = boss_on = boss_done = bosshp = streak = lance = 0;
  clear_bombs();
  bomb_t = wave == 1 ? 175 : 100;
  utimer = next_ufo_frames();
  dive_t = next_dive_frames();
  state = ST_PLAY;

  draw_shields();
  draw_fleet();
  hud();
}

static void start_game(void) {
  score10 = 0;
  next_life = 500;
  lives = 3;
  wave = 1;
  start_wave();
}

static void ufo_gone(void) {
  ustate = UFO_OFF;
  utimer = next_ufo_frames();
  bb_spr_hide(SLOT_SAUCER);
  bb_spr_hide(SLOT_RAY);
}

/* The cannon is gone, and all that flew with it. */
static void lose_cannon(void) {
  unsigned char y;
  streak = dpick_on = don = 0;
  bb_sfx(SFX_BOOM);
  bb_spr_hide(SLOT_CANNON);
  bb_spr_hide(SLOT_DIVER);
  ufo_gone();
  clear_bombs();
  --lives;
  hud();
  state = ST_DEAD;
  dead_t = 120;
  if (lives) return;
  state = ST_OVER;
  dead_t = 100;
  for (y = 10; y < 17; ++y)
    bb_text(11, y, "                  ", BB_BLACK); /* a plate */
  bb_text(15, 11, "GAME  OVER", BB_RED);
  best10 = bb_best(15, 13, score10, best10);
  bb_text(14, 15, "PRESS  FIRE", BB_WHITE);
}

static void step_fleet(void) {
  unsigned char r, c, hit = 0;
  int ax;
  if (fdrop_next) {
    fy += march_drop_px();
    fdir = -fdir;
    fdrop_next = 0;
  } else {
    fx += (int)fdir * 12;
    fanim ^= 1;
    for (c = 0, ax = fx; c < acols; ++c, ax += ALIEN_DX) {
      if (ax >= 2 && ax + ALIEN_W <= FIELD_W - 2) continue;
      for (r = 0; r < arows; ++r) hit |= grid[r][c];
    }
    if (hit) fdrop_next = 1;
  }
  turn_fleet();
  if (falive) bb_sfx(SFX_STEP_1 + (fbeat++ & 3));
}

/* The blocks in a box are gone; for a shot, which stops there, only one is.
 * Returns whether there was any. */
static unsigned char hit_shields(int x0, int y0, int x1, int y1,
                                 unsigned char shot) {
  unsigned char s, r, c, hit = 0;
  int sx, sy;
  if (y1 <= SHIELD_Y || y0 >= SHIELD_Y + 3 * SHIELD_SZ) return 0;
  for (s = 0; s < 4; ++s) {
    sx = SHIELD_X0 + s * SHIELD_DX;
    if (x1 <= sx || x0 >= sx + 4 * SHIELD_SZ) continue;
    for (c = 0; c < 4; ++c, sx += SHIELD_SZ) {
      if (x0 >= sx + SHIELD_SZ || x1 <= sx) continue;
      for (r = 0, sy = SHIELD_Y; r < 3; ++r, sy += SHIELD_SZ) {
        if (!shield[s][r][c] || y1 <= sy || y0 >= sy + SHIELD_SZ) continue;
        shield[s][r][c] = 0;
        draw_shield(s, c);
        if (shot) return 1;
        hit = 1;
      }
    }
  }
  return hit;
}

static void plow_shields(void) {
  unsigned char r, c;
  int ax, ay = fy;
  for (r = 0; r < arows; ++r, ay += ALIEN_DY) {
    if (ay + ALIEN_H <= SHIELD_Y) continue;
    for (c = 0, ax = fx; c < acols; ++c, ax += ALIEN_DX)
      if (grid[r][c]) hit_shields(ax, ay, ax + ALIEN_W, ay + ALIEN_H, 0);
  }
}

/* A bomb at x, y, if there are not too many. */
static void add_bomb(int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_BOMBS; ++i) {
    if (bon[i]) continue;
    bon[i] = 1;
    bx[i] = x << 4;
    by[i] = y << 4;
    return;
  }
}

/* The lowest invader of column c is in this row, counted from 1; 0: none. */
static unsigned char lowest(unsigned char c) {
  unsigned char r = arows;
  while (r && !grid[r - 1][c]) --r;
  return r;
}

/* From any column; a WICKED crew lets every other bomb go from the one nearest above the cannon. */
static void drop_bomb(void) {
  unsigned char c, k;
  int off, least = 32767;
  bomb_t = next_bomb_frames();
  if (!falive) return;
  do c = bb_rnd() % acols;
  while (!lowest(c));
  if (bb_ai_level == BB_WICKED && bb_rnd() & 1)
    for (k = 0; k < acols; ++k) {
      off = bb_abs(fx + k * ALIEN_DX - (px >> 4));
      if (!lowest(k) || off >= least) continue;
      least = off;
      c = k;
    }
  add_bomb(fx + c * ALIEN_DX + ALIEN_W / 2 - 4,
           fy + (lowest(c) - 1) * ALIEN_DY + ALIEN_H);
}

static void send_ufo(void) {
  udir = bb_rnd() & 1 ? 1 : -1;
  ux = udir > 0 ? -(UFO_W << 4) : FIELD_W << 4;
  bon[UFO_BOMB] = 0;
  bb_sfx(SFX_UFO);
  if (wave > 1 && !ray_used && bb_rnd() < 90) {
    ray_used = 1;
    ustate = UFO_TRACK;
    utimer = 200;
  } else {
    ustate = UFO_FLY;
    ubomb_t = 151; /* just clear of the shields beside the middle */
  }
}

/* The ray takes all that is under the saucer. */
static void fire_laser(void) {
  int x = ux >> 4, ax;
  unsigned char r, c;
  bb_sfx(SFX_BEAM);
  for (c = 0, ax = fx; c < acols; ++c, ax += ALIEN_DX) {
    if (ax >= x + UFO_W || ax + ALIEN_W <= x) continue;
    for (r = 0; r < arows; ++r) {
      if (!grid[r][c]) continue;
      remove_alien(r, c, 0);
      add_score((3 - row_kind[r]) * wave);
    }
  }
  hit_shields(x, 0, x + UFO_W, FIELD_H, 0);
  ax = px >> 4;
  if (ax < x + UFO_W && ax + ALIEN_W > x) lose_cannon();
}

static void start_boss(void) {
  bosshp = 8 + 8 * (wave / 5);
  bossdir = bb_rnd() & 1 ? 1 : -1;
  bossx = bossdir > 0 ? 0 : (FIELD_W - BOSS_W) << 4;
  boss_phase = 0;
  boss_on = 1;
  boss_fire_t = 70;
  bb_spr_size(SLOT_BOSS, 1, 1);
  bb_music(SONG_MOTHERSHIP);
  bb_sfx(SFX_UFO);
}

/* The player's shot, as it goes this frame, is in the box at x, y. */
static int shot_x, shot_top, shot_low;
static unsigned char shot_in(int x, int y, unsigned char w, unsigned char h) {
  return shot_on && shot_x < x + w && shot_x + 8 > x && shot_top < y + h &&
         shot_low > y;
}

static void end_shot(void) {
  shot_on = lancing = 0;
  bb_spr_hide(SLOT_SHOT);
}

/* One more hit in a row, and what it counts: a lance is worth once more for
 * each it has hit. The count goes round the nineties, for its two digits. */
static unsigned char count_hit(void) {
  unsigned char times = streak_mult();
  if (++streak % 10 == 0) {
    lance = 1;
    bb_sfx(SFX_CHARGE);
  }
  if (streak == 100) streak = 90;
  return lancing ? times * lancing++ : times;
}

/* It hit something worth this much, `times` over. */
static void score_hit(unsigned int pts10, unsigned char times) {
  pts10 *= times;
  bb_pop(SPR_POINTS, to_sx(shotx) + 2, to_sy(shot_top << 4) + 6, pts10 * 10,
         times, times > 1 ? BB_YELLOW : BB_WHITE);
  if (!lancing) end_shot();
  if (!lance) bb_sfx(SFX_BOOM);
  add_score(pts10);
}

static void update_boss(void) {
  int step = (boss_speed_px() * 8 + 12) / 25, x, y;
  boss_phase += 2;
  bossx += bossdir > 0 ? step : -step;
  if (bossx < 0) {
    bossx = 0;
    bossdir = 1;
  }
  if (bossx > (FIELD_W - BOSS_W) << 4) {
    bossx = (FIELD_W - BOSS_W) << 4;
    bossdir = -1;
  }
  x = bossx >> 4;
  y = boss_y_px();
  bb_spr(SLOT_BOSS, SPR_MOTHER, to_sx(bossx), to_sy(y << 4));
  if (boss_fire_t && --boss_fire_t == 0) {
    add_bomb(x + 17, y + BOSS_H);
    add_bomb(x + BOSS_W / 2, y + BOSS_H);
    add_bomb(x + BOSS_W - 17, y + BOSS_H);
    bb_sfx(SFX_SHOOT);
    boss_fire_t = boss_volley_frames();
  }
  if (!shot_in(x, y, BOSS_W, BOSS_H)) return;
  end_shot();
  score_hit(1, 1);
  if (--bosshp) return;
  boss_on = 0;
  boss_done = 1;
  bb_spr_hide(SLOT_BOSS);
  add_score(50 * wave);
}

static void diver_gone(void) {
  don = 0;
  bb_spr_hide(SLOT_DIVER);
}

/* It falls towards the cannon, through the shields. */
static void fly_diver(void) {
  int x, y, cpx = px >> 4;
  dy += 48;
  dx += bb_clamp(px - dx, -19, 19);
  x = dx >> 4;
  y = dy >> 4;
  hit_shields(x + 6, y + 6, x + ALIEN_W - 6, y + ALIEN_H - 6, 0);
  if (x < cpx + ALIEN_W - 11 && x + ALIEN_W - 11 > cpx &&
      y + ALIEN_H > FIELD_H - 18 && y + 6 < FIELD_H) {
    lose_cannon();
  } else if (y + ALIEN_H >= FIELD_H) {
    diver_gone();
    bb_sfx(SFX_BOOM);
  } else {
    bb_spr(SLOT_DIVER, SPR_DIVER_SQUID + dkind, to_sx(dx), to_sy(dy));
  }
}

/* From the third wave on an invader leaves the fleet now and then. */
static void update_diver(void) {
  if (don) {
    fly_diver();
  } else if (dpick_on) {
    if (!grid[dpick_r][dpick_c]) {
      dpick_on = 0;
    } else if (--dpick_t == 0) {
      remove_alien(dpick_r, dpick_c, 0);
      dx = (fx + dpick_c * ALIEN_DX) << 4;
      dy = (fy + dpick_r * ALIEN_DY) << 4;
      dkind = row_kind[dpick_r];
      don = 1;
      dpick_on = 0;
      bb_sfx(SFX_UFO);
    }
  } else if (wave >= 3 && !boss_on) {
    if (dive_t) --dive_t;
    if (dive_t || falive < 6) return;
    dive_t = next_dive_frames();
    dpick_c = bb_rnd() % acols;
    dpick_r = lowest(dpick_c) - 1;
    dpick_on = dpick_r < arows;
    dpick_t = 39;
  }
}

static void update_ufo(void) {
  int away;
  if (utimer) --utimer;
  switch (ustate) {
  case UFO_OFF:
    if (!utimer && falive) send_ufo();
    return;
  case UFO_FLY:
    away = 25 + (bb_frames & 1);
    ux += udir > 0 ? away : -away;
    if (ux > FIELD_W << 4 || ux < -(UFO_W << 4)) {
      ufo_gone(); /* its bomb falls on */
      return;
    }
    if (ubomb_t && --ubomb_t == 0) {
      bon[UFO_BOMB] = 1;
      bx[UFO_BOMB] = ux + ((UFO_W / 2 - 2) << 4);
      by[UFO_BOMB] = (UFO_Y + 12) << 4;
    }
    break;
  case UFO_TRACK:
    ux += bb_clamp(px - ux, -74, 74);
    if (!utimer ||
        (utimer <= 110 && still_t >= 20 && bb_abs(ux - px) < 14 << 4)) {
      ustate = UFO_CHARGE;
      utimer = 95;
      bb_sfx(SFX_CHARGE);
    }
    break;
  case UFO_CHARGE:
    bb_spr_color(SLOT_SAUCER, bb_frames & 2 ? BB_WHITE : BB_RED);
    if (!utimer) {
      ustate = UFO_FIRE;
      utimer = 20;
      fire_laser();
      if (state != ST_PLAY) return;
    }
    break;
  default: /* UFO_FIRE: one tall sprite, here and there down the ray, is all of
              it to the eye */
    bb_spr_size(SLOT_RAY, 0, 1);
    bb_spr(SLOT_RAY, SPR_RAY, to_sx(ux), 20 + (bb_frames & 3) * 42);
    if (!utimer) {
      bb_sfx(SFX_BOOM);
      ufo_gone();
      return;
    }
  }
  bb_spr(SLOT_SAUCER, SPR_SAUCER, to_sx(ux), to_sy(UFO_Y << 4));
  if (ustate != UFO_FIRE && shot_in(ux >> 4, UFO_Y, UFO_W, UFO_H)) {
    bon[UFO_BOMB] = 0;
    end_shot();
    score_hit((1 + bb_rnd() % 6) * 5, 1);
    ufo_gone();
  }
}

/* It takes a moment to get going, and less to stop. */
static void move_cannon(void) {
  int target = 0;
  if (bb_btn(BB_LEFT)) target -= cannon_speed;
  if (bb_btn(BB_RIGHT)) target += cannon_speed;
  if (target)
    still_t = 0;
  else if (still_t < 20)
    ++still_t;
  if (pvx < target) {
    pvx += pvx < 0 ? 20 : 14;
    if (pvx > target) pvx = target;
  } else if (pvx > target) {
    pvx -= pvx > 0 ? 20 : 14;
    if (pvx < target) pvx = target;
  }
  px += pvx;
  if (px < 0 || px > (FIELD_W - ALIEN_W) << 4) {
    px = px < 0 ? 0 : (FIELD_W - ALIEN_W) << 4;
    pvx = 0;
  }
  bb_spr(SLOT_CANNON, SPR_CANNON, to_sx(px) + 4, 174);
  if (lance && bb_frames & 8) bb_spr_color(SLOT_CANNON, BB_YELLOW);
}

/* Hold to fire, one shot at a time. */
static void move_shot(void) {
  if (!shot_on) {
    if (grace_t || !bb_btn(BB_FIRE)) return;
    shot_on = 1;
    shotx = px + ((ALIEN_W / 2 - 4) << 4);
    shoty = (FIELD_H - 28) << 4;
    lancing = lance;
    lance = 0;
    bb_spr_size(SLOT_SHOT, 0, lancing);
    bb_sfx(lancing ? SFX_BEAM : SFX_SHOOT);
    if (lancing) hud();
  }
  shot_x = shotx >> 4;
  shot_low = (shoty >> 4) + 16;
  shoty -= shot_speed;
  shot_top = shoty >> 4;
}

static void march(void) {
  march_ms += 20;
  if (march_ms >= march_target && !rows_left && set_made == 3) {
    march_ms = 0;
    step_fleet();
  } else {
    show_fleet();
  }
}

/* The shot against the fleet, from the lowest row up. */
static void shoot_fleet(void) {
  unsigned char r, c, m;
  int ax, ay = fy + arows * ALIEN_DY;
  for (r = arows; r--;) {
    ay -= ALIEN_DY;
    if (shot_top >= ay + ALIEN_H || shot_low <= ay) continue;
    for (c = 0, ax = fx; c < acols; ++c, ax += ALIEN_DX) {
      if (!grid[r][c] || !shot_in(ax, ay, ALIEN_W, ALIEN_H)) continue;
      remove_alien(r, c, 1);
      m = count_hit();
      score_hit((3 - row_kind[r]) * wave, m);
      return;
    }
  }
}

static void move_bombs(void) {
  unsigned char i;
  int x, y, low, off;
  for (i = 0; i < NBOMBS; ++i) {
    if (!bon[i]) continue;
    x = bx[i] >> 4;
    y = by[i] >> 4;
    by[i] += bomb_step;
    low = (by[i] >> 4) + 12;
    if (hit_shields(x, y, x + 4, low, 1)) {
      bon[i] = 0;
      continue;
    }
    /* the cannon: its barrel is narrower than its foot */
    off = x - (px >> 4);
    if (y < FIELD_H && ((low > FIELD_H - 28 && off > 4 && off < ALIEN_W - 8) ||
                        (low > FIELD_H - 12 && off > -4 && off < ALIEN_W))) {
      lose_cannon();
      return;
    }
    if (low > FIELD_H) bon[i] = 0;
  }
}

/* They take turns at the two sprites. */
static void show_bombs(void) {
  static unsigned char next;
  unsigned char i = ++next & 3, y, slot = SLOT_BOMB0;
  for (y = 0; y < NBOMBS && slot <= SLOT_BOMB1; ++y) {
    if (bon[i]) bb_spr(slot++, SPR_BOMB, to_sx(bx[i]) - 6, to_sy(by[i]) - 4);
    if (++i == NBOMBS) i = 0;
  }
  while (slot <= SLOT_BOMB1) bb_spr_hide(slot++);
}

/* An invader reached the ground. */
static unsigned char landed(void) {
  unsigned char r, c;
  int low = fy + (arows - 1) * ALIEN_DY + ALIEN_H;
  for (r = arows; r-- && low >= FIELD_H; low -= ALIEN_DY)
    for (c = 0; c < acols; ++c)
      if (grid[r][c]) return 1;
  return 0;
}

static void update_play(void) {
  if (falive) march(); /* first, ahead of the beam */
  if (grace_t) --grace_t;
  move_cannon();
  move_shot();
  if (don)
    bb_pop_on = 0;
  else if (!bb_pop_show(SLOT_DIVER, SPR_POINTS))
    bb_spr_hide(SLOT_DIVER);
  if (burst_t && !--burst_t && ustate != UFO_FIRE) bb_spr_hide(SLOT_RAY);
  if (falive && !boss_on && bomb_t && --bomb_t == 0) drop_bomb();

  if (shot_on && !lancing &&
      hit_shields(shot_x, shot_top, shot_x + 8, shot_low, 1))
    end_shot();
  if (shot_on) shoot_fleet();
  if (don && shot_in(dx >> 4, dy >> 4, ALIEN_W, ALIEN_H)) {
    diver_gone();
    count_hit();
    score_hit((3 - dkind) * wave, 2);
  }
  if (fy + arows * ALIEN_DY > SHIELD_Y) plow_shields();
  move_bombs();
  if (state == ST_PLAY) update_diver();
  if (state == ST_PLAY && landed()) {
    lives = 1; /* the last */
    end_shot();
    lose_cannon();
  }
  if (state == ST_PLAY) update_ufo();
  if (state != ST_PLAY) return;
  if (boss_on) update_boss();

  if (shot_on) {
    if (shoty < 0) { /* a miss */
      if (lancing < 2) streak = 0;
      end_shot();
      hud();
    } else {
      bb_spr(SLOT_SHOT, SPR_LASER, to_sx(shotx), to_sy(shoty));
      if (lancing) bb_spr_color(SLOT_SHOT, BB_YELLOW);
    }
  }
  if (falive || boss_on || don) return;
  ufo_gone();
  if (wave % 5 == 0 && !boss_done) {
    bon[UFO_BOMB] = 0;
    start_boss();
  } else {
    bb_sfx(SFX_CLEAR);
    bb_text(15, 10, "WAVE CLEAR", BB_GREEN);
    ++wave;
    dead_t = 75;
    state = ST_WIN;
  }
}

static void show_title(void) {
  bb_colors(BB_BLACK, BB_BLACK, BB_BLUE, BB_PURPLE);
  bb_splits_on(4);
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_INVASION);
  bb_show_best(14, 0, best10);
  state = ST_TITLE;
}

int main(void) {
  unsigned char drawings = 0;
  bb_init();
  set_bands();
  show_title();
  for (;;) {
    bb_frame();
    if (dead_t && state != ST_PLAY) --dead_t;
    switch (state) {
    case ST_TITLE:
      bb_ai_choice(16);
      bb_press_fire(18, BB_YELLOW);
      bb_spr(SLOT_SAUCER, SPR_SAUCER, (int)(bb_frames % 360u) - 24, 10);
      if (bb_btnp(BB_FIRE)) start_game();
      break;
    case ST_PLAY:
      do update_play();
      while (state == ST_PLAY && bb_again());
      if (cheer_t && !--cheer_t) hud();
      if (state == ST_PLAY) show_bombs();
      if (!(++drawings & 7)) bb_char_scroll_down(TILE_STAR);
      break;
    case ST_DEAD:
      bb_poke(0xd020, dead_t > 111 && dead_t & 1 ? BB_RED : BB_BLACK);
      if (dead_t) break;
      grace_t = 60;
      state = ST_PLAY;
      break;
    case ST_WIN:
      if (!dead_t) start_wave();
      break;
    default: /* ST_OVER */
      if (dead_t) break;
      if (bb_btnp(BB_FIRE)) start_game();
      if (bb_btnp(BB_LEFT | BB_RIGHT)) show_title(); /* another level of AI */
    }
  }
}
