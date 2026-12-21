/* Defender - marching alien fleet, crumbling shields, saucers, divers and
 * a wave-5 mothership. Inspired by Space Invaders (1978).
 *
 *   joystick left/right  move cannon       fire  shoot
 *
 * Hits in a row raise the score multiplier (up to x8). Watch for saucers
 * that stop to charge a death ray, and lone divers breaking formation. */

#include "bb.h"
#include "assets.h"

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

/* game states */
#define ST_TITLE 0
#define ST_PLAY  1
#define ST_DEAD  2
#define ST_WIN   3
#define ST_OVER  4

/* saucer modes */
#define UFO_OFF    0
#define UFO_FLY    1
#define UFO_TRACK  2
#define UFO_CHARGE 3
#define UFO_FIRE   4

static unsigned char state;
static unsigned char grid[MAX_ROWS][MAX_COLS];
static unsigned char row_kind[MAX_ROWS];
static unsigned char arows, acols, falive;
static int fx, fy;       /* formation top-left in logical px */
static signed char fdir; /* +1 right, -1 left */
static unsigned char fdrop_next, fanim, fbeat;
static unsigned int march_ms, march_target;

static unsigned char shield[4][3][4];

/* cannon: logical x in 1/16 px (0 .. (480-36)*16), vx in 1/16 px/frame */
static int px, pvx;
static unsigned int still_t;
static unsigned int grace_t;
static unsigned int dead_t;

/* player shot: logical 1/16 px */
static int shotx, shoty;
static unsigned char shot_on;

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
  unsigned char m = 1 + streak / 3;
  return m > 8 ? 8 : m;
}

static unsigned char kind_pts10(unsigned char k) {
  if (k == 0) return 3;
  if (k == 1) return 2;
  return 1;
}

static void hud(void) {
  unsigned char i, m = streak_mult();
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_num(3, 0, score10, 5, BB_WHITE);
  bb_text(8, 0, "0", BB_WHITE);
  bb_text(14, 0, "WAVE", BB_GREY);
  bb_num(19, 0, wave, 2, BB_LIGHTGREY);
  for (i = 0; i < 4; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, i < lives ? TILE_HEART : 32,
                    i < lives ? BB_RED : BB_BLACK);
  }
  bb_num(8, 24, streak, 2, BB_YELLOW);
  bb_text(11, 24, "IN A ROW", BB_YELLOW);
  bb_text(21, 24, "X", BB_LIGHTGREEN);
  bb_num(22, 24, m, 1, BB_LIGHTGREEN);
  if (m < 8) {
    bb_num(25, 24, (unsigned int)(3 - (streak % 3)), 1, BB_WHITE);
    bb_text(27, 24, "FOR X", BB_YELLOW);
    bb_num(32, 24, (unsigned int)(m + 1), 1, BB_LIGHTGREEN);
  } else {
    bb_text(25, 24, "MAX MULT", BB_LIGHTGREEN);
  }
}

static void add_score(unsigned int pts10) {
  score10 += pts10;
  while (score10 >= next_life) {
    ++lives;
    next_life += 1000;
  }
  hud();
}

static unsigned char alien_tile(unsigned char k) {
  if (k == 0) return (unsigned char)(TILE_SQUID_A_L + fanim * 2);
  if (k == 1) return (unsigned char)(TILE_CRAB_A_L + fanim * 2);
  return (unsigned char)(TILE_OCTO_A_L + fanim * 2);
}

static unsigned char alien_tx(unsigned char c) {
  int ax = fx + (int)c * ALIEN_DX;
  unsigned char tx;
  if (ax < 0) ax = 0;
  if (ax > 456) ax = 456;
  tx = (unsigned char)(((unsigned int)ax * 43u) >> 9);
  return tx > 38 ? 38 : tx;
}

static unsigned char alien_ty(unsigned char r) {
  int ay = fy + (int)r * ALIEN_DY;
  unsigned char ty;
  if (ay < 0) ay = 0;
  ty = (unsigned char)(1u + (((unsigned int)ay * 47u) >> 10));
  if (ty > 22) ty = 22;
  return ty;
}

static const unsigned char city_top_lut[40] = {
  0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1,
  0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0};
static const unsigned char city_a_lut[40] = {
  1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0,
  0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};

static unsigned char stage_bg_tile(unsigned char tx, unsigned char ty) {
  unsigned char in_shield;
  if (ty == 2) {
    if (tx == 2) return TILE_MOON_1;
    if (tx == 3) return TILE_MOON_2;
  } else if (ty == 3) {
    if (tx == 2) return TILE_MOON_3;
    if (tx == 3) return TILE_MOON_4;
  }
  if (ty >= 1 && ty <= 18) {
    if (ty <= 17 && (((unsigned int)tx * 7 + (unsigned int)ty * 13) & 31) == 0)
      return TILE_STAR;
    if (ty >= 13) return TILE_SKY_DITHER;
    return 32;
  }
  if (ty == 21) {
    in_shield = (tx >= 5 && tx <= 8) || (tx >= 14 && tx <= 17) ||
                (tx >= 23 && tx <= 26) || (tx >= 32 && tx <= 35);
    if (!in_shield && city_top_lut[tx]) return TILE_CITY_TOP;
    return 32;
  }
  if (ty == 22) return city_a_lut[tx] ? TILE_CITY_A : TILE_CITY_B;
  if (ty == 23) return TILE_GROUND;
  return 32;
}

static void erase_alien_at(unsigned char tx, unsigned char ty) {
  unsigned char cur = bb_tile(tx, ty);
  if (cur >= TILE_SQUID_A_L && cur <= TILE_OCTO_B_R)
    bb_set_tile(tx, ty, stage_bg_tile(tx, ty));
  if (tx + 1 < 40) {
    cur = bb_tile((unsigned char)(tx + 1), ty);
    if (cur >= TILE_SQUID_A_L && cur <= TILE_OCTO_B_R)
      bb_set_tile((unsigned char)(tx + 1), ty,
                  stage_bg_tile((unsigned char)(tx + 1), ty));
  }
}

static unsigned char shield_tile(unsigned char r, unsigned char c) {
  if (r == 0) {
    if (c == 0) return TILE_SHIELD_TL;
    if (c == 3) return TILE_SHIELD_TR;
    return TILE_SHIELD_TM;
  }
  if (r == 2) {
    if (c == 1) return TILE_SHIELD_BL;
    if (c == 2) return TILE_SHIELD_BR;
  }
  return TILE_SHIELD_3;
}

static void draw_fleet(unsigned char show) {
  unsigned char r, c, tx, ty, t, col, bg;
  unsigned int roff, off;
  for (r = 0; r < arows; ++r) {
    ty = alien_ty(r);
    roff = (unsigned int)ty * 40;
    t = show ? alien_tile(row_kind[r]) : 32;
    col = bb_tile_color[t];
    for (c = 0; c < acols; ++c) {
      if (!grid[r][c]) continue;
      tx = alien_tx(c);
      off = roff + tx;
      if (show) {
        BB_SCREEN[off] = t;
        BB_COLOR[off] = col;
        if (tx + 1 < 40) {
          BB_SCREEN[off + 1] = (unsigned char)(t + 1);
          BB_COLOR[off + 1] = col;
        }
      } else {
        if (BB_SCREEN[off] >= TILE_SQUID_A_L &&
            BB_SCREEN[off] <= TILE_OCTO_B_R) {
          bg = stage_bg_tile(tx, ty);
          BB_SCREEN[off] = bg;
          BB_COLOR[off] = bb_tile_color[bg];
        }
        if (tx + 1 < 40 && BB_SCREEN[off + 1] >= TILE_SQUID_A_L &&
            BB_SCREEN[off + 1] <= TILE_OCTO_B_R) {
          bg = stage_bg_tile((unsigned char)(tx + 1), ty);
          BB_SCREEN[off + 1] = bg;
          BB_COLOR[off + 1] = bb_tile_color[bg];
        }
      }
    }
  }
}

static void draw_shields(void) {
  unsigned char s, r, c, tx, ty;
  for (s = 0; s < 4; ++s) {
    for (r = 0; r < 3; ++r) {
      ty = 19 + r;
      for (c = 0; c < 4; ++c) {
        tx = 5 + s * 9 + c;
        bb_set_tile(
          tx, ty, shield[s][r][c] ? shield_tile(r, c) : stage_bg_tile(tx, ty));
      }
    }
  }
}

static unsigned int march_interval_ms(void) {
  unsigned int total, scale, ms;
  if (!falive) return 65;
  total = (unsigned int)arows * acols;
  if (wave >= 5)
    scale = 72;
  else
    scale = 100 - (wave - 1) * 7;
  ms = ((unsigned int)520 * falive / total) * scale / 100;
  return ms < 65 ? 65 : ms;
}

static int march_drop_px(void) {
  if (wave >= 4) return 16;
  return 8 + (int)wave * 2;
}

static unsigned int first_bomb_frames(void) {
  return wave == 1 ? 175 : 100;
}

static unsigned int next_bomb_frames(void) {
  unsigned char th, lv, lo, hi, span;
  if (wave == 1) {
    lo = 50;
    hi = 150;
  } else {
    th = (wave - 1) % 5;
    lv = wave - 1;
    if (lv > 5) lv = 5;
    if (th == 0) {
      lo = 60 - lv * 4;
      if (lo < 30) lo = 30;
      hi = 200 - lv * 15;
      if (hi < 90) hi = 90;
    } else if (th == 1) {
      lo = 50 - lv * 3;
      if (lo < 25) lo = 25;
      hi = 150 - lv * 12;
      if (hi < 75) hi = 75;
    } else if (th == 2) {
      lo = 35 - lv * 2;
      if (lo < 20) lo = 20;
      hi = 100 - lv * 8;
      if (hi < 55) hi = 55;
    } else if (th == 3) {
      lo = 45 - lv * 3;
      if (lo < 22) lo = 22;
      hi = 120 - lv * 10;
      if (hi < 60) hi = 60;
    } else {
      lo = 30 - lv * 2;
      if (lo < 18) lo = 18;
      hi = 85 - lv * 7;
      if (hi < 50) hi = 50;
    }
    lo = (lo + 1) >> 1;
    hi = hi >> 1;
  }
  span = hi - lo + 1;
  return lo + (bb_rnd() % span);
}

static unsigned int next_ufo_frames(void) {
  return (unsigned int)(6 + (bb_rnd() % 7)) * 50;
}

static unsigned int next_dive_frames(void) {
  return (unsigned int)(7 + (bb_rnd() % 6)) * 50;
}

static unsigned int boss_number(void) {
  unsigned int n = wave / 5;
  return n ? n : 1;
}

static unsigned int boss_speed_px(void) {
  return 78 + 14 * (boss_number() - 1);
}

static unsigned int boss_volley_frames(void) {
  int cs = 105 - 9 * (int)(boss_number() - 1);
  if (cs < 42) cs = 42;
  return (unsigned int)((cs + 1) >> 1);
}

static int boss_y_px(void) {
  return BOSS_Y + ((int)bb_sin(boss_phase) * 26) / 127;
}

static void clear_bombs(void) {
  unsigned char i;
  for (i = 0; i < NBOMBS; ++i) bon[i] = 0;
  bb_spr_hide(SLOT_BOMB0);
  bb_spr_hide(SLOT_BOMB1);
}

static void start_wave(void) {
  unsigned char th, r, c, s, has_shields;
  int grid_w;
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_STAGE);
  bb_split_mc(0, 0, BB_BLACK, BB_BLACK, BB_BLUE, BB_DARKGREY);
  bb_split_mc(1, 23, BB_GREEN, BB_BLACK, BB_DARKGREY, BB_BROWN);
  bb_split(2, 24, BB_BROWN, BB_BLACK);
  bb_splits_on(3);
  bb_music(SONG_TITLE);

  th = (wave - 1) % 5;
  if (th == 0) {
    arows = (wave == 1) ? 4 : 5;
    acols = 10;
    row_kind[0] = 0;
    row_kind[1] = 1;
    row_kind[2] = 1;
    row_kind[3] = 2;
    row_kind[4] = 2;
    bomb_spd_px = (wave == 1) ? 128 : 160;
    has_shields = 1;
  } else if (th == 1) {
    arows = (wave == 2) ? 5 : 6;
    acols = 10;
    row_kind[0] = 0;
    row_kind[1] = 1;
    row_kind[2] = 1;
    row_kind[3] = 2;
    row_kind[4] = 2;
    row_kind[5] = 2;
    bomb_spd_px = 200;
    has_shields = 1;
  } else if (th == 2) {
    arows = 3;
    acols = 10;
    row_kind[0] = 0;
    row_kind[1] = 1;
    row_kind[2] = 2;
    bomb_spd_px = 180;
    has_shields = 0;
  } else if (th == 3) {
    arows = 4;
    acols = 10;
    row_kind[0] = 0;
    row_kind[1] = 0;
    row_kind[2] = 1;
    row_kind[3] = 2;
    bomb_spd_px = 220;
    has_shields = 1;
  } else {
    arows = 6;
    acols = 8;
    row_kind[0] = 0;
    row_kind[1] = 0;
    row_kind[2] = 1;
    row_kind[3] = 1;
    row_kind[4] = 2;
    row_kind[5] = 2;
    bomb_spd_px = 200;
    has_shields = 0;
  }
  bomb_step = (unsigned char)(((unsigned int)bomb_spd_px * 8 + 12) / 25);

  falive = arows * acols;
  for (r = 0; r < MAX_ROWS; ++r)
    for (c = 0; c < MAX_COLS; ++c)
      grid[r][c] = (r < arows && c < acols) ? 1 : 0;

  grid_w = (int)acols * ALIEN_DX - 5;
  fx = (FIELD_W - grid_w) / 2;
  fy = 40;
  fdir = 1;
  fdrop_next = 0;
  fanim = 0;
  march_ms = 0;
  march_target = march_interval_ms();

  for (s = 0; s < 4; ++s)
    for (r = 0; r < 3; ++r)
      for (c = 0; c < 4; ++c) shield[s][r][c] = has_shields;

  px = ((FIELD_W - ALIEN_W) / 2) << 4;
  pvx = 0;
  still_t = 0;
  grace_t = 0;
  shot_on = 0;
  clear_bombs();
  bomb_t = first_bomb_frames();
  ustate = UFO_OFF;
  ray_used = 0;
  utimer = next_ufo_frames();
  ubomb_t = 0;
  dive_t = next_dive_frames();
  dpick_on = 0;
  don = 0;
  boss_on = 0;
  boss_done = 0;
  bosshp = 0;
  streak = 0;
  state = ST_PLAY;

  draw_shields();
  draw_fleet(1);
  hud();
}

static void start_game(void) {
  score10 = 0;
  next_life = 500;
  lives = 3;
  wave = 1;
  start_wave();
}

static void enter_over(void) {
  if (score10 > best10) best10 = score10;
  state = ST_OVER;
  dead_t = 100;
  bb_spr_hide(SLOT_CANNON);
  bb_spr_hide(SLOT_RAY);
  bb_text(15, 11, "GAME  OVER", BB_RED);
  bb_text(14, 14, "PRESS  FIRE", BB_WHITE);
}

static void lose_cannon(void) {
  streak = 0;
  dpick_on = 0;
  don = 0;
  ustate = UFO_OFF;
  bb_sfx(SFX_BOOM);
  bb_spr_hide(SLOT_CANNON);
  bb_spr_hide(SLOT_DIVER);
  bb_spr_hide(SLOT_SAUCER);
  bb_spr_hide(SLOT_RAY);
  if (lives > 0) --lives;
  hud();
  if (lives == 0) {
    enter_over();
  } else {
    clear_bombs();
    state = ST_DEAD;
    dead_t = 120;
  }
}

static void step_fleet(void) {
  unsigned char r, c, hit = 0;
  int ax;
  draw_fleet(0);
  if (fdrop_next) {
    fy += march_drop_px();
    fdir = -fdir;
    fdrop_next = 0;
  } else {
    fx += (int)fdir * 12;
    fanim ^= 1;
    for (r = 0; r < arows; ++r) {
      for (c = 0; c < acols; ++c) {
        if (!grid[r][c]) continue;
        ax = fx + (int)c * ALIEN_DX;
        if (ax < 2 || ax + ALIEN_W > FIELD_W - 2) hit = 1;
      }
    }
    if (hit) fdrop_next = 1;
  }
  draw_fleet(1);
  if (falive) bb_sfx(SFX_STEP_1 + (fbeat++ & 3));
}

static void plow_shields(void) {
  unsigned char r, c, s, sr, sc;
  int ax, ay, sx, sy;
  for (r = 0; r < arows; ++r) {
    ay = fy + (int)r * ALIEN_DY;
    if (ay + ALIEN_H <= SHIELD_Y || ay >= SHIELD_Y + 3 * SHIELD_SZ) continue;
    for (c = 0; c < acols; ++c) {
      if (!grid[r][c]) continue;
      ax = fx + (int)c * ALIEN_DX;
      for (s = 0; s < 4; ++s) {
        for (sr = 0; sr < 3; ++sr) {
          sy = SHIELD_Y + (int)sr * SHIELD_SZ;
          if (ay >= sy + SHIELD_SZ || ay + ALIEN_H <= sy) continue;
          for (sc = 0; sc < 4; ++sc) {
            if (!shield[s][sr][sc]) continue;
            sx = SHIELD_X0 + (int)s * SHIELD_DX + (int)sc * SHIELD_SZ;
            if (ax < sx + SHIELD_SZ && ax + ALIEN_W > sx) {
              shield[s][sr][sc] = 0;
              bb_set_tile(5 + s * 9 + sc, 19 + sr,
                          stage_bg_tile(5 + s * 9 + sc, 19 + sr));
            }
          }
        }
      }
    }
  }
}

static unsigned char hit_shield_box(int x0, int y0, int x1, int y1) {
  unsigned char s, r, c;
  int sx, sy;
  if (y1 <= SHIELD_Y || y0 >= SHIELD_Y + 3 * SHIELD_SZ) return 0;
  for (s = 0; s < 4; ++s) {
    for (r = 0; r < 3; ++r) {
      sy = SHIELD_Y + (int)r * SHIELD_SZ;
      if (y1 <= sy || y0 >= sy + SHIELD_SZ) continue;
      for (c = 0; c < 4; ++c) {
        if (!shield[s][r][c]) continue;
        sx = SHIELD_X0 + (int)s * SHIELD_DX + (int)c * SHIELD_SZ;
        if (x0 < sx + SHIELD_SZ && x1 > sx) {
          shield[s][r][c] = 0;
          bb_set_tile(5 + s * 9 + c, 19 + r,
                      stage_bg_tile(5 + s * 9 + c, 19 + r));
          return 1;
        }
      }
    }
  }
  return 0;
}

static signed char free_bomb(void) {
  unsigned char i;
  for (i = 0; i < MAX_BOMBS; ++i)
    if (!bon[i]) return (signed char)i;
  return -1;
}

static void drop_bomb(void) {
  unsigned char cands[MAX_COLS], nc = 0, c, r, pick;
  signed char bi;
  bomb_t = next_bomb_frames();
  for (c = 0; c < acols; ++c) {
    for (r = arows; r > 0; --r) {
      if (grid[r - 1][c]) {
        cands[nc++] = (unsigned char)(((r - 1) << 4) | c);
        break;
      }
    }
  }
  if (!nc) return;
  bi = free_bomb();
  if (bi < 0) return;
  pick = cands[bb_rnd() % nc];
  r = pick >> 4;
  c = pick & 15;
  bon[bi] = 1;
  bx[bi] = (fx + (int)c * ALIEN_DX + ALIEN_W / 2 - 4) << 4;
  by[bi] = (fy + (int)r * ALIEN_DY + ALIEN_H) << 4;
}

static void send_ufo(void) {
  udir = (bb_rnd() & 1) ? 1 : -1;
  ux = (udir > 0) ? -(UFO_W << 4) : (FIELD_W << 4);
  bon[UFO_BOMB] = 0;
  bb_sfx(SFX_UFO);
  if (wave > 1 && !ray_used && bb_rnd() < 90) {
    ray_used = 1;
    ustate = UFO_TRACK;
    utimer = 200;
  } else {
    ustate = UFO_FLY;
    ubomb_t = 150;
  }
}

static void ufo_gone(void) {
  ustate = UFO_OFF;
  utimer = next_ufo_frames();
  bb_spr_hide(SLOT_SAUCER);
  bb_spr_hide(SLOT_RAY);
}

static unsigned char fire_laser(void) {
  int bx0 = ux >> 4;
  int bx1 = bx0 + UFO_W;
  int ax, sx, cpx;
  unsigned char r, c, s, sr, sc;
  bb_sfx(SFX_BEAM);
  for (r = 0; r < arows; ++r) {
    for (c = 0; c < acols; ++c) {
      if (!grid[r][c]) continue;
      ax = fx + (int)c * ALIEN_DX;
      if (ax < bx1 && ax + ALIEN_W > bx0) {
        grid[r][c] = 0;
        --falive;
        march_target = march_interval_ms();
        erase_alien_at(alien_tx(c), alien_ty(r));
        add_score((unsigned int)kind_pts10(row_kind[r]) * wave);
      }
    }
  }
  for (s = 0; s < 4; ++s) {
    for (sr = 0; sr < 3; ++sr) {
      for (sc = 0; sc < 4; ++sc) {
        if (!shield[s][sr][sc]) continue;
        sx = SHIELD_X0 + (int)s * SHIELD_DX + (int)sc * SHIELD_SZ;
        if (sx < bx1 && sx + SHIELD_SZ > bx0) {
          shield[s][sr][sc] = 0;
          bb_set_tile(5 + s * 9 + sc, 19 + sr,
                      stage_bg_tile(5 + s * 9 + sc, 19 + sr));
        }
      }
    }
  }
  cpx = px >> 4;
  if (cpx < bx1 && cpx + ALIEN_W > bx0) {
    lose_cannon();
    return 1;
  }
  return 0;
}

static void start_boss(void) {
  unsigned int n = boss_number();
  bosshp = (unsigned char)(16 + 8 * (n - 1));
  bossdir = (bb_rnd() & 1) ? 1 : -1;
  bossx = (bossdir > 0) ? 0 : ((FIELD_W - BOSS_W) << 4);
  boss_phase = 0;
  boss_on = 1;
  boss_fire_t = 70;
  bb_spr_size(SLOT_BOSS, 1, 1);
  bb_music(SONG_BOSS);
  bb_sfx(SFX_UFO);
}

static void update_boss(void) {
  int step, byp, bxp, xs[3];
  unsigned char k;
  signed char bi;
  if (!boss_on) return;
  boss_phase += 2;
  step = (int)((boss_speed_px() * 8 + 12) / 25);
  bossx += bossdir > 0 ? step : -step;
  if (bossx < 0) {
    bossx = 0;
    bossdir = 1;
  }
  if (bossx > ((FIELD_W - BOSS_W) << 4)) {
    bossx = (FIELD_W - BOSS_W) << 4;
    bossdir = -1;
  }
  byp = boss_y_px();
  bb_spr(SLOT_BOSS, SPR_MOTHER, to_sx(bossx), to_sy(byp << 4));
  if (boss_fire_t > 0) --boss_fire_t;
  if (boss_fire_t == 0) {
    bxp = bossx >> 4;
    xs[0] = bxp + 17;
    xs[1] = bxp + BOSS_W / 2;
    xs[2] = bxp + BOSS_W - 17;
    for (k = 0; k < 3; ++k) {
      bi = free_bomb();
      if (bi >= 0) {
        bon[bi] = 1;
        bx[bi] = xs[k] << 4;
        by[bi] = (byp + BOSS_H) << 4;
      }
    }
    bb_sfx(SFX_SHOOT);
    boss_fire_t = boss_volley_frames();
  }
}

static unsigned char update_diver(void) {
  unsigned char r, c, s, sr, sc;
  int aim, dpx, dpy, cpx, sx, sy;
  if (don) {
    dy += 48;
    aim = px - dx;
    if (aim > 19)
      aim = 19;
    else if (aim < -19)
      aim = -19;
    dx += aim;
    dpx = dx >> 4;
    dpy = dy >> 4;
    for (s = 0; s < 4; ++s) {
      for (sr = 0; sr < 3; ++sr) {
        sy = SHIELD_Y + (int)sr * SHIELD_SZ;
        if (dpy + ALIEN_H - 6 <= sy || dpy + 6 >= sy + SHIELD_SZ) continue;
        for (sc = 0; sc < 4; ++sc) {
          if (!shield[s][sr][sc]) continue;
          sx = SHIELD_X0 + (int)s * SHIELD_DX + (int)sc * SHIELD_SZ;
          if (dpx + 6 < sx + SHIELD_SZ && dpx + ALIEN_W - 6 > sx) {
            shield[s][sr][sc] = 0;
            bb_set_tile(5 + s * 9 + sc, 19 + sr,
                        stage_bg_tile(5 + s * 9 + sc, 19 + sr));
          }
        }
      }
    }
    cpx = px >> 4;
    if (dpx + 6 < cpx + ALIEN_W - 5 && dpx + ALIEN_W - 6 > cpx + 5 &&
        dpy + ALIEN_H - 6 > FIELD_H - 24 && dpy + 6 < FIELD_H) {
      don = 0;
      bb_spr_hide(SLOT_DIVER);
      return 1;
    }
    if (dpy + ALIEN_H >= FIELD_H) {
      don = 0;
      bb_spr_hide(SLOT_DIVER);
      bb_sfx(SFX_BOOM);
    } else {
      bb_spr(SLOT_DIVER, SPR_DIVER, to_sx(dx), to_sy(dy));
    }
    return 0;
  }
  if (dpick_on) {
    if (!grid[dpick_r][dpick_c]) {
      dpick_on = 0;
    } else if (dpick_t <= 1) {
      grid[dpick_r][dpick_c] = 0;
      --falive;
      march_target = march_interval_ms();
      erase_alien_at(alien_tx(dpick_c), alien_ty(dpick_r));
      dx = (fx + (int)dpick_c * ALIEN_DX) << 4;
      dy = (fy + (int)dpick_r * ALIEN_DY) << 4;
      dkind = row_kind[dpick_r];
      don = 1;
      dpick_on = 0;
      bb_sfx(SFX_UFO);
    } else {
      --dpick_t;
    }
    return 0;
  }
  if (wave < 3 || boss_on) return 0;
  if (dive_t > 0) --dive_t;
  if (dive_t > 0 || falive < 6) return 0;
  dive_t = next_dive_frames();
  c = bb_rnd() % acols;
  for (r = arows; r > 0; --r) {
    if (grid[r - 1][c]) {
      dpick_on = 1;
      dpick_r = r - 1;
      dpick_c = c;
      dpick_t = 40;
      break;
    }
  }
  return 0;
}

static unsigned char update_ufo(int old_sy, int new_sy) {
  int diff, ux_px, sx_px;
  if (ustate == UFO_OFF) {
    if (utimer > 0) --utimer;
    if (utimer == 0 && falive > 0) send_ufo();
    return 0;
  }
  if (ustate == UFO_FLY) {
    diff = 25 + (int)(bb_frames & 1);
    ux += udir > 0 ? diff : -diff;
    if (ux > (FIELD_W << 4) || ux + (UFO_W << 4) < 0) {
      bon[UFO_BOMB] = 0;
      ufo_gone();
      return 0;
    }
    bb_spr(SLOT_SAUCER, SPR_SAUCER, to_sx(ux), to_sy(UFO_Y << 4));
    if (ubomb_t > 0) {
      --ubomb_t;
      if (ubomb_t == 0 && !bon[UFO_BOMB]) {
        bon[UFO_BOMB] = 1;
        bx[UFO_BOMB] = ux + ((UFO_W / 2 - 2) << 4);
        by[UFO_BOMB] = (UFO_Y + 12) << 4;
      }
    }
  } else if (ustate == UFO_TRACK) {
    diff = px - ux;
    if (diff > 74)
      diff = 74;
    else if (diff < -74)
      diff = -74;
    ux += diff;
    bb_spr(SLOT_SAUCER, SPR_SAUCER, to_sx(ux), to_sy(UFO_Y << 4));
    if (utimer > 0) --utimer;
    diff = ux - px;
    if (diff < 0) diff = -diff;
    if (utimer == 0 ||
        (200 - utimer >= 90 && diff < (14 << 4) && still_t >= 20)) {
      ustate = UFO_CHARGE;
      utimer = 95;
      bb_sfx(SFX_CHARGE);
    }
  } else if (ustate == UFO_CHARGE) {
    bb_spr(SLOT_SAUCER, SPR_SAUCER, to_sx(ux), to_sy(UFO_Y << 4));
    bb_spr_color(SLOT_SAUCER, (bb_frames & 2) ? BB_WHITE : BB_RED);
    if (utimer > 0) --utimer;
    if (utimer == 0) {
      ustate = UFO_FIRE;
      utimer = 20;
      if (fire_laser()) return 1;
    }
  } else if (ustate == UFO_FIRE) {
    bb_spr(SLOT_SAUCER, SPR_SAUCER, to_sx(ux), to_sy(UFO_Y << 4));
    bb_spr(SLOT_RAY, SPR_RAY, to_sx(ux), 164);
    if (utimer > 0) --utimer;
    if (utimer == 0) {
      bb_sfx(SFX_BOOM);
      ufo_gone();
    }
  }
  if (shot_on && ustate != UFO_OFF && ustate != UFO_FIRE) {
    sx_px = shotx >> 4;
    ux_px = ux >> 4;
    if (sx_px < ux_px + UFO_W && sx_px + 8 > ux_px && new_sy < UFO_Y + UFO_H &&
        old_sy + 16 > UFO_Y) {
      shot_on = 0;
      bon[UFO_BOMB] = 0;
      bb_spr_hide(SLOT_SHOT);
      bb_sfx(SFX_BOOM);
      add_score((unsigned int)(1 + (bb_rnd() % 6)) * 5);
      ufo_gone();
    }
  }
  return 0;
}

static void update_play(void) {
  int target, old_sy, new_sy, sx_px, by_old, by_new, bx_px, cpx, ax, ay, bxp,
    byp;
  unsigned char i, r, c, shot_over = 0, shown = 0, idx;
  unsigned char m;

  if ((bb_frames & 15) == 0) bb_char_scroll_down(TILE_STAR);
  if (grace_t > 0) --grace_t;

  /* cannon movement with spool-up & braking */
  target = 0;
  if (bb_btn(BB_LEFT)) target -= 64;
  if (bb_btn(BB_RIGHT)) target += 64;
  if (target)
    still_t = 0;
  else if (still_t < 60000u)
    ++still_t;

  if (pvx < target) {
    pvx += (pvx < 0) ? 20 : 14;
    if (pvx > target) pvx = target;
  } else if (pvx > target) {
    pvx -= (pvx > 0) ? 20 : 14;
    if (pvx < target) pvx = target;
  }
  px += pvx;
  if (px < 0) {
    px = 0;
    pvx = 0;
  }
  if (px > ((FIELD_W - ALIEN_W) << 4)) {
    px = (FIELD_W - ALIEN_W) << 4;
    pvx = 0;
  }
  bb_spr(SLOT_CANNON, SPR_CANNON, to_sx(px) + 4, 176);

  /* hold to fire, one shot at a time */
  if (!shot_on && !grace_t && bb_btn(BB_FIRE)) {
    shot_on = 1;
    shotx = px + ((ALIEN_W / 2 - 4) << 4);
    shoty = (FIELD_H - 28) << 4;
    bb_sfx(SFX_SHOOT);
  }

  /* move player shot */
  old_sy = shoty >> 4;
  if (shot_on) {
    shoty -= 134;
    if (shoty < 0) shot_over = 1;
  }
  new_sy = shoty >> 4;

  /* fleet march */
  if (falive) {
    march_ms += 20;
    if (march_ms >= march_target) {
      march_ms = 0;
      step_fleet();
    }
  }

  /* enemy bomb timer */
  if (falive && !boss_on) {
    if (bomb_t > 0) --bomb_t;
    if (bomb_t == 0) drop_bomb();
  }

  /* player shot vs shields */
  if (shot_on) {
    sx_px = shotx >> 4;
    if (hit_shield_box(sx_px, new_sy, sx_px + 8, old_sy + 16)) {
      shot_on = 0;
      bb_spr_hide(SLOT_SHOT);
    }
  }

  /* player shot vs formation */
  if (shot_on && falive) {
    sx_px = shotx >> 4;
    for (r = arows; r > 0 && shot_on; --r) {
      ay = fy + (int)(r - 1) * ALIEN_DY;
      if (new_sy >= ay + ALIEN_H || old_sy + 16 <= ay) continue;
      for (c = 0; c < acols; ++c) {
        if (!grid[r - 1][c]) continue;
        ax = fx + (int)c * ALIEN_DX;
        if (sx_px < ax + ALIEN_W && sx_px + 8 > ax) {
          grid[r - 1][c] = 0;
          --falive;
          march_target = march_interval_ms();
          erase_alien_at(alien_tx(c), alien_ty(r - 1));
          shot_on = 0;
          bb_spr_hide(SLOT_SHOT);
          m = streak_mult();
          if (streak < 24) ++streak;
          add_score((unsigned int)kind_pts10(row_kind[r - 1]) * wave * m);
          bb_sfx(SFX_BOOM);
          break;
        }
      }
    }
  }

  /* player shot vs diver */
  if (shot_on && don) {
    sx_px = shotx >> 4;
    ax = dx >> 4;
    ay = dy >> 4;
    if (sx_px < ax + ALIEN_W && sx_px + 8 > ax && new_sy < ay + ALIEN_H &&
        old_sy + 16 > ay) {
      shot_on = 0;
      don = 0;
      bb_spr_hide(SLOT_SHOT);
      bb_spr_hide(SLOT_DIVER);
      if (streak < 24) ++streak;
      add_score((unsigned int)kind_pts10(dkind) * wave * 2);
      bb_sfx(SFX_BOOM);
    }
  }

  /* invaders plow shields */
  if (falive && fy + (int)arows * ALIEN_DY > SHIELD_Y) plow_shields();

  /* enemy bombs move & collide */
  cpx = px >> 4;
  for (i = 0; i < NBOMBS; ++i) {
    if (!bon[i]) continue;
    by_old = by[i] >> 4;
    by[i] += bomb_step;
    by_new = by[i] >> 4;
    bx_px = bx[i] >> 4;
    if (hit_shield_box(bx_px, by_old, bx_px + 4, by_new + 12)) {
      bon[i] = 0;
      continue;
    }
    if ((bx_px < cpx + ALIEN_W - 8 && bx_px + 4 > cpx + 8 &&
         by_new + 12 > FIELD_H - 28 && by_old < FIELD_H) ||
        (bx_px < cpx + ALIEN_W && bx_px + 4 > cpx &&
         by_new + 12 > FIELD_H - 12 && by_old < FIELD_H)) {
      bon[i] = 0;
      lose_cannon();
      return;
    }
    if (by_new + 12 > FIELD_H) bon[i] = 0;
  }

  /* display up to 2 bomb sprites (multiplexing if >2 active) */
  bb_spr_hide(SLOT_BOMB0);
  bb_spr_hide(SLOT_BOMB1);
  for (i = 0; i < NBOMBS && shown < 2; ++i) {
    idx = (unsigned char)(i + (bb_frames & 3));
    if (idx >= NBOMBS) idx -= NBOMBS;
    if (!bon[idx]) continue;
    bb_spr(SLOT_BOMB0 + shown, SPR_BOMB, to_sx(bx[idx]), to_sy(by[idx]));
    ++shown;
  }

  /* diver update */
  if (update_diver()) {
    lose_cannon();
    return;
  }

  /* check if invaders landed */
  if (falive) {
    for (r = arows; r > 0; --r) {
      if (fy + (int)(r - 1) * ALIEN_DY + ALIEN_H < FIELD_H) break;
      for (c = 0; c < acols; ++c) {
        if (grid[r - 1][c]) {
          lives = 0;
          clear_bombs();
          shot_on = 0;
          ustate = UFO_OFF;
          bb_sfx(SFX_BOOM);
          bb_spr_hide(SLOT_CANNON);
          bb_spr_hide(SLOT_SHOT);
          bb_spr_hide(SLOT_SAUCER);
          hud();
          state = ST_DEAD;
          dead_t = 35;
          return;
        }
      }
    }
  }

  /* saucer & ray */
  if (update_ufo(old_sy, new_sy)) return;

  /* mothership */
  update_boss();
  if (shot_on && boss_on) {
    sx_px = shotx >> 4;
    bxp = bossx >> 4;
    byp = boss_y_px();
    if (sx_px < bxp + BOSS_W && sx_px + 8 > bxp && new_sy < byp + BOSS_H &&
        old_sy + 16 > byp) {
      shot_on = 0;
      bb_spr_hide(SLOT_SHOT);
      --bosshp;
      add_score(1);
      bb_sfx(SFX_BOOM);
      if (bosshp == 0) {
        boss_on = 0;
        boss_done = 1;
        bb_spr_hide(SLOT_BOSS);
        add_score((unsigned int)50 * wave);
      }
    }
  }

  /* expire missed player shot */
  if (shot_over && shot_on) {
    shot_on = 0;
    streak = 0;
    hud();
    bb_spr_hide(SLOT_SHOT);
  }
  if (shot_on) {
    bb_spr(SLOT_SHOT, SPR_LASER, to_sx(shotx), to_sy(shoty));
  }

  /* formation cleared? */
  if (!falive && !boss_on && !don) {
    ustate = UFO_OFF;
    bb_spr_hide(SLOT_SAUCER);
    bb_spr_hide(SLOT_RAY);
    if ((wave % 5) == 0 && !boss_done) {
      bon[UFO_BOMB] = 0;
      start_boss();
    } else {
      bb_sfx(SFX_CLEAR);
      ++wave;
      dead_t = 75;
      state = ST_WIN;
    }
  }
}

static void show_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_BLACK, BB_DARKGREY);
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_TITLE);
  if (best10) {
    bb_text(14, 19, "BEST", BB_YELLOW);
    bb_num(19, 19, best10, 5, BB_WHITE);
    bb_text(24, 19, "0", BB_WHITE);
  }
  state = ST_TITLE;
}

int main(void) {
  bb_init();
  show_title();
  for (;;) {
    bb_frame();
    if (state == ST_TITLE) {
      bb_text(14, 21, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
              BB_LIGHTGREEN);
      bb_spr(SLOT_SAUCER, SPR_SAUCER, 148, 86);
      if (bb_btnp(BB_FIRE)) start_game();
    } else if (state == ST_PLAY) {
      update_play();
    } else if (state == ST_DEAD) {
      if (dead_t > 112)
        bb_poke(0xd020, (dead_t & 1) ? BB_RED : BB_BLACK);
      else
        bb_poke(0xd020, BB_BLACK);
      if (dead_t > 0) --dead_t;
      if (dead_t == 0) {
        bb_poke(0xd020, BB_BLACK);
        clear_bombs();
        if (lives == 0) {
          enter_over();
        } else {
          grace_t = 60;
          state = ST_PLAY;
        }
      }
    } else if (state == ST_WIN) {
      if (dead_t > 0) --dead_t;
      if (dead_t == 0) start_wave();
    } else if (state == ST_OVER) {
      if (dead_t > 0)
        --dead_t;
      else if (bb_btnp(BB_FIRE))
        start_game();
    }
  }
}
