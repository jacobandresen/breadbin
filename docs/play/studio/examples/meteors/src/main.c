/* Meteors - thrust, spin and split asteroids in C64 bitmap mode + 16 rotated
 * ship sprites.
 *
 *   left/right  rotate      up    thrust
 *   fire        shoot       down  hyperspace
 *
 * Rocks are blitted with BB_FLIP (30x faster than plotting), keeping a full
 * field of rocks + ship + saucer + shots + crystals at 50 fps on a 1 MHz 6502. */

#include "bb.h"
#include "assets.h"

#define SLOT_SHIP    0
#define SLOT_SHOT0   1
#define SLOT_SHOT1   2
#define SLOT_SHOT2   3
#define SLOT_SAUCER  4
#define SLOT_ESHOT   5
#define SLOT_CRYSTAL 6
#define SLOT_SHOT3   7

#define STATE_TITLE 0
#define STATE_PLAY  1
#define STATE_DEAD  2
#define STATE_OVER  3

#define MAX_ROCKS    48
#define MAX_SHOTS    6
#define MAX_ESHOTS   2
#define MAX_CRYSTALS 3

/* Logical square field is 0..65535 (unsigned 16-bit wraparound) at 50 fps.
 * 1.0 field/sec = 65536 / 50 = 1310.72 pos-units/frame. */
#define TURN_RATE     751   /* 16-bit angle units/frame (~206.3 deg/s) */
#define THRUST_ACC    40    /* quarter-pos-units/frame^2 */
#define MAX_VEL       2621  /* quarter-pos-units/frame (0.500 field/s) */
#define BULLET_SPEED  887   /* pos-units/frame (~0.677 field/s) */
#define ESHOT_SPEED   501   /* pos-units/frame (~0.382 field/s) */
#define BULLET_TTL    42    /* 0.84 s at 50 fps */
#define FIRE_COOLDOWN 11    /* 0.22 s at 50 fps (~4.55 shots/s) */
#define SHIP_INVULN   125   /* 2.50 s */
#define RESPAWN_DELAY 80    /* 1.60 s */
#define OVER_DELAY    100   /* 2.00 s */
#define CRYSTAL_TTL   350   /* 7.00 s */
#define SAUCER_SPEED  173   /* pos-units/frame (~8.22 s crossing) */
#define SAUCER_TIME   411   /* 8.22 s */

/* Collision radii in 16-bit field units (65536 = 1.0 field side) */
#define RAD_LARGE     3855  /* diameter ~ 0.1176 */
#define RAD_MEDIUM    2120  /* diameter ~ 0.0647 */
#define RAD_SMALL     1060  /* diameter ~ 0.0324 */
#define RAD_SHIP      1060
#define RAD_CRYSTAL   867
#define RAD_SAUCER_L  1542
#define RAD_SAUCER_S  867
#define SAFE_RAD      10600 /* ~ 0.1617 */

/* Pre-drawn bitmap rocks (2 bytes x 16 rows = 16x16, 2x12, 1x8) for fast BB_FLIP blits */
static const unsigned char rock_lg[32] = {
  0x0f, 0xe0, 0x30, 0x18, 0x40, 0x04, 0x80, 0x02,
  0x80, 0x01, 0x40, 0x01, 0x80, 0x02, 0x80, 0x04,
  0x80, 0x02, 0x80, 0x01, 0x40, 0x01, 0x20, 0x02,
  0x40, 0x04, 0x20, 0x08, 0x18, 0x30, 0x07, 0xc0
};
static const unsigned char rock_md[24] = {
  0x1f, 0x00, 0x60, 0x80, 0x80, 0x40, 0x80, 0x20,
  0x40, 0x20, 0x80, 0x40, 0x80, 0x20, 0x80, 0x40,
  0x40, 0x80, 0x21, 0x00, 0x1e, 0x00, 0x00, 0x00
};
static const unsigned char rock_sm[8] = {
  0x3c, 0x42, 0x81, 0x82, 0x81, 0x42, 0x3c, 0x00
};

/* Octant atan lookup: round(atan(i/32) * 256 / (2*pi)) for i = 0..32 */
static const unsigned char shot_slots[4] = {
  SLOT_SHOT0, SLOT_SHOT1, SLOT_SHOT2, SLOT_SHOT3
};

/* ship */
static unsigned int sx, sy, sang, invuln;
static int svx, svy;
static unsigned char ship_alive, fire_cd, respawn_t, over_t;

/* player shots */
static unsigned int bx[MAX_SHOTS], by[MAX_SHOTS];
static int bvx[MAX_SHOTS], bvy[MAX_SHOTS];
static unsigned char bttl[MAX_SHOTS];

/* enemy shots */
static unsigned int ex[MAX_ESHOTS], ey[MAX_ESHOTS];
static int evx[MAX_ESHOTS], evy[MAX_ESHOTS];
static unsigned char ettl[MAX_ESHOTS];

/* rocks */
static unsigned int rx[MAX_ROCKS], ry[MAX_ROCKS];
static int rvx[MAX_ROCKS], rvy[MAX_ROCKS];
static unsigned char rsz[MAX_ROCKS]; /* 0=off, 3=large, 2=med, 1=small */
static unsigned char rdx[MAX_ROCKS], rdy[MAX_ROCKS], rvis[MAX_ROCKS];

/* saucer */
static unsigned int ux, uy, utimer, saucer_cd;
static int uvx;
static unsigned char uon, ubig, ufire_t, uwave_t;

/* crystals */
static unsigned int crx[MAX_CRYSTALS], cry[MAX_CRYSTALS], crttl[MAX_CRYSTALS];
static int crvx[MAX_CRYSTALS], crvy[MAX_CRYSTALS];

/* session */
static unsigned int score, best, next_extra;
static unsigned char state, lives, wave, streak, beat_t, beat_n, in_bmp;

static int scr_x(unsigned int x) {
  return (int)((x >> 8) + (x >> 10));
}

static int scr_y(unsigned int y) {
  return (int)(16 + (y >> 9) + (y >> 11) + (y >> 12));
}

static int scale127(signed char c, int s) {
  long p = (long)c * s;
  if (p >= 0) return (int)((p + 64) >> 7);
  return -(int)((-p + 64) >> 7);
}

static int apply_drag(int v) {
  if (v > 0) return v - ((v * 7 + 512) >> 10);
  if (v < 0) return v + (((-v) * 7 + 512) >> 10);
  return 0;
}

static unsigned int rock_rad(unsigned char sz) {
  if (sz == 3) return RAD_LARGE;
  if (sz == 2) return RAD_MEDIUM;
  return RAD_SMALL;
}

static unsigned int saucer_rad(void) {
  return ubig ? RAD_SAUCER_L : RAD_SAUCER_S;
}

/* Wrapped circle overlap in 16-bit field units */
static unsigned char circle_hit(unsigned int x1, unsigned int y1,
                                unsigned int x2, unsigned int y2,
                                unsigned int rad) {
  int dx = (int)(x1 - x2);
  int dy = (int)(y1 - y2);
  int ax = dx >> 5;
  int ay = dy >> 5;
  int r = (int)(rad >> 5);
  unsigned int d2, r2;
  if (ax < -r || ax > r || ay < -r || ay > r) return 0;
  d2 = (unsigned int)(ax * ax) + (unsigned int)(ay * ay);
  r2 = (unsigned int)(r * r);
  return d2 <= r2;
}

/* Longer-range wrapped distance check (for SAFE_RAD / hyperspace) */
static unsigned char far_enough(unsigned int x1, unsigned int y1,
                                unsigned int x2, unsigned int y2,
                                unsigned int min_d) {
  int dx = (int)(x1 - x2);
  int dy = (int)(y1 - y2);
  int ax = dx >> 7;
  int ay = dy >> 7;
  int r = (int)((min_d + 127) >> 7);
  if (ax < -r || ax > r || ay < -r || ay > r) return 1;
  return (unsigned int)(ax * ax) + (unsigned int)(ay * ay) > (unsigned int)(r * r);
}

static unsigned char streak_mult(void) {
  unsigned char m = (unsigned char)(1 + streak / 5);
  if (m > 4) m = 4;
  return m;
}

static unsigned char wave_pace_pct(unsigned char w) {
  if (w <= 1) return 65;
  if (w == 2) return 85;
  return 100;
}

static unsigned int saucer_spawn_min(unsigned char w) {
  unsigned char lv = w > 1 ? (unsigned char)(w - 1) : 0;
  if (lv > 6) lv = 6;
  return (unsigned int)(450 - (unsigned int)lv * 30);
}

static unsigned int saucer_spawn_max(unsigned char w) {
  unsigned char lv = w > 1 ? (unsigned char)(w - 1) : 0;
  if (lv > 6) lv = 6;
  return (unsigned int)(900 - (unsigned int)lv * 60);
}

static unsigned char saucer_fire_cd(unsigned char w) {
  unsigned char lv = w > 1 ? (unsigned char)(w - 1) : 0;
  unsigned char cd;
  if (lv > 6) lv = 6;
  cd = (unsigned char)(70 - lv * 6);
  if (cd < 35) cd = 35;
  return cd;
}

static void draw_hud(void) {
  char b[3];
  if (!in_bmp) return;
  bb_btext(1, 0, "SCR");
  bb_bnum(5, 0, score, 5);
  bb_btext(10, 0, "0");
  b[0] = 'X';
  b[1] = (char)('0' + streak_mult());
  b[2] = 0;
  bb_btext(13, 0, b);
  bb_btext(18, 0, "W");
  b[0] = (char)('0' + (wave / 10));
  b[1] = (char)('0' + (wave % 10));
  bb_btext(19, 0, b);
  bb_btext(25, 0, "SHIPS");
  b[0] = (char)('0' + (lives > 9 ? 9 : lives));
  b[1] = 0;
  bb_btext(31, 0, b);
}

static void award(unsigned int pts_tens) {
  score += pts_tens;
  while (score >= next_extra) {
    if (lives < 99) ++lives;
    next_extra += 1000;
    bb_sfx(SFX_CRYSTAL);
  }
  draw_hud();
}

static void blit_rock_at(unsigned char sz, unsigned char col, unsigned char y) {
  bb_pen(BB_FLIP);
  if (sz == 3) bb_blit((int)col << 3, (int)y, rock_lg, 2, 16);
  else if (sz == 2) bb_blit((int)col << 3, (int)y, rock_md, 2, 12);
  else bb_blit((int)col << 3, (int)y, rock_sm, 1, 8);
}

static void rock_screen_pos(unsigned char i, unsigned char *col, unsigned char *py) {
  int px = scr_x(rx[i]);
  int y = scr_y(ry[i]);
  unsigned char hw = rsz[i] == 3 ? 8 : rsz[i] == 2 ? 6 : 4;
  unsigned char maxc = rsz[i] == 1 ? 39 : 38;
  px -= hw;
  y -= hw;
  if (px < 0) px = 0;
  if ((px >> 3) > (int)maxc) px = (int)maxc << 3;
  if (y < 8) y = 8;
  if (y > 184) y = 184;
  *col = (unsigned char)(px >> 3);
  *py = (unsigned char)y;
}

static void erase_rock(unsigned char i) {
  if (rvis[i] && in_bmp) {
    blit_rock_at(rsz[i], rdx[i], rdy[i]);
    rvis[i] = 0;
  }
}

static void draw_rock(unsigned char i) {
  unsigned char col, py;
  if (!in_bmp || !rsz[i]) return;
  rock_screen_pos(i, &col, &py);
  if (rvis[i] && col == rdx[i] && py == rdy[i]) return;
  if (rvis[i]) blit_rock_at(rsz[i], rdx[i], rdy[i]);
  rdx[i] = col;
  rdy[i] = py;
  blit_rock_at(rsz[i], col, py);
  rvis[i] = 1;
}

static void spawn_rock(unsigned int x, unsigned int y, unsigned char sz, int vx, int vy) {
  unsigned char i;
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (rsz[i]) continue;
    rsz[i] = sz;
    rx[i] = x;
    ry[i] = y;
    rvx[i] = vx;
    rvy[i] = vy;
    rvis[i] = 0;
    draw_rock(i);
    return;
  }
}

static void random_rock_vel(unsigned char sz, unsigned char w, int *vx, int *vy) {
  unsigned int smin, smax, sp;
  unsigned char dir;
  if (sz == 3) { smin = 50; smax = 104; }
  else if (sz == 2) { smin = 87; smax = 183; }
  else { smin = 154; smax = 289; }
  sp = bb_rnd_range(smin, smax);
  sp = (unsigned int)((unsigned long)sp * wave_pace_pct(w) / 100);
  dir = bb_rnd();
  *vx = scale127(bb_cos(dir), (int)sp);
  *vy = scale127(bb_sin(dir), (int)sp);
}

static void split_rock(unsigned int x, unsigned int y, unsigned char sz, int pvx, int pvy) {
  unsigned char child, dir, k;
  signed char cx, cy, sign;
  unsigned int smin, smax, kick;
  unsigned int nx, ny;
  int nvx, nvy;
  if (sz <= 1) return;
  child = (unsigned char)(sz - 1);
  smin = child == 2 ? 87 : 154;
  smax = child == 2 ? 183 : 289;
  dir = bb_rnd();
  cx = bb_cos(dir);
  cy = bb_sin(dir);
  for (k = 0; k < 2; ++k) {
    sign = k == 0 ? 1 : -1;
    kick = bb_rnd_range(smin, smax);
    kick = (unsigned int)((unsigned long)kick * 6 * wave_pace_pct(wave) / 1000);
    nx = x + (unsigned int)(sign * scale127(cx, 580));
    ny = y + (unsigned int)(sign * scale127(cy, 580));
    nvx = pvx + sign * scale127(cx, (int)kick);
    nvy = pvy + sign * scale127(cy, (int)kick);
    spawn_rock(nx, ny, child, nvx, nvy);
  }
}

static void setup_bitmap(void) {
  unsigned char i;
  in_bmp = 1;
  bb_bitmap(BB_PURPLE, BB_BLACK);
  bb_ink(0, 0, 12, 1, BB_WHITE, BB_BLACK);
  bb_ink(12, 0, 12, 1, BB_YELLOW, BB_BLACK);
  bb_ink(24, 0, 16, 1, BB_RED, BB_BLACK);
  bb_ink(0, 1, 40, 12, BB_PURPLE, BB_BLACK);
  bb_ink(0, 13, 40, 12, BB_PINK, BB_BLACK);
  bb_pen(BB_DRAW);
  for (i = 0; i < 24; ++i) {
    bb_plot((int)((i * 53 + 17) % 316), 14 + (int)((i * 37 + 11) % 180));
  }
  bb_split(0, 0, BB_BLACK, BB_BLUE);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  draw_hud();
}

static void start_wave(void) {
  unsigned char i, n;
  unsigned int cx, cy, x, y;
  int vx, vy;
  for (i = 0; i < MAX_ROCKS; ++i) {
    erase_rock(i);
    rsz[i] = 0;
  }
  if (!in_bmp) setup_bitmap();
  n = (unsigned char)(2 + wave);
  if (n > 14) n = 14;
  cx = ship_alive ? sx : 32768u;
  cy = ship_alive ? sy : 32768u;
  for (i = 0; i < n; ++i) {
    do {
      x = bb_rnd16();
      y = bb_rnd16();
    } while (!far_enough(x, y, cx, cy, SAFE_RAD));
    random_rock_vel(3, wave, &vx, &vy);
    spawn_rock(x, y, 3, vx, vy);
  }
  beat_t = 30;
  draw_hud();
}

static void respawn_ship(void) {
  sx = 32768u;
  sy = 32768u;
  svx = 0;
  svy = 0;
  sang = 0;
  invuln = SHIP_INVULN;
  fire_cd = 0;
  ship_alive = 1;
}

static void start_game(void) {
  unsigned char i;
  score = 0;
  next_extra = 1000;
  lives = 3;
  wave = 1;
  streak = 0;
  uon = 0;
  for (i = 0; i < MAX_SHOTS; ++i) bttl[i] = 0;
  for (i = 0; i < MAX_ESHOTS; ++i) ettl[i] = 0;
  for (i = 0; i < MAX_CRYSTALS; ++i) crttl[i] = 0;
  bb_spr_all_hide();
  saucer_cd = bb_rnd_range(saucer_spawn_min(1), saucer_spawn_max(1));
  setup_bitmap();
  respawn_ship();
  start_wave();
  state = STATE_PLAY;
}

static void kill_ship(void) {
  if (!ship_alive) return;
  ship_alive = 0;
  bb_spr_hide(SLOT_SHIP);
  streak = 0;
  bb_sfx(SFX_BOOM);
  if (lives > 0) --lives;
  draw_hud();
  if (lives == 0) {
    if (score > best) best = score;
    state = STATE_OVER;
    over_t = OVER_DELAY;
    bb_btext(15, 11, "GAME  OVER");
    bb_btext(14, 14, "PRESS  FIRE");
  } else {
    state = STATE_DEAD;
    respawn_t = RESPAWN_DELAY;
  }
}

static void spawn_saucer(void) {
  unsigned char pct, from_left;
  if (score < 500) {
    ubig = 1;
  } else {
    pct = (unsigned char)(33 + (wave - 1) * 5);
    if (pct > 75) pct = 75;
    ubig = ((unsigned int)bb_rnd() * 100 >= (unsigned int)pct * 256) ? 1 : 0;
  }
  from_left = bb_rnd() & 1;
  ux = from_left ? 0u : 65535u;
  uy = 4096u + ((unsigned int)bb_rnd() * 224u);
  uvx = from_left ? SAUCER_SPEED : -SAUCER_SPEED;
  utimer = SAUCER_TIME;
  ufire_t = (unsigned char)(saucer_fire_cd(wave) >> 1);
  uwave_t = 0;
  uon = 1;
}

static void saucer_fire(void) {
  unsigned char i, a;
  signed char jitter;
  int dx, dy;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (ettl[i]) continue;
    dx = (int)(((long)sx - (long)ux) >> 2);
    dy = (int)(((long)sy - (long)uy) >> 2);
    a = bb_atan2(dy, dx);
    if (ubig) {
      jitter = (signed char)((bb_rnd() % 27) - 13);
    } else {
      jitter = (signed char)((bb_rnd() % 3) - 1);
    }
    a = (unsigned char)(a + (unsigned char)jitter);
    ex[i] = ux;
    ey[i] = uy;
    evx[i] = scale127(bb_cos(a), ESHOT_SPEED);
    evy[i] = scale127(bb_sin(a), ESHOT_SPEED);
    ettl[i] = BULLET_TTL;
    bb_sfx(SFX_FIRE);
    return;
  }
}

static void fly_saucer(void) {
  if (uon) {
    ux += (unsigned int)uvx;
    uwave_t += 4;
    uy += (unsigned int)(bb_sin(uwave_t) >> 1);
    if (ufire_t > 0) --ufire_t;
    if (ufire_t == 0 && ship_alive) {
      saucer_fire();
      ufire_t = saucer_fire_cd(wave);
    }
    if (utimer > 0) --utimer;
    if (utimer == 0) {
      uon = 0;
      bb_spr_hide(SLOT_SAUCER);
    } else {
      bb_spr(SLOT_SAUCER, SPR_SAUCER, scr_x(ux) - 10, scr_y(uy) - 6);
      if (ufire_t < 16) {
        bb_spr_color(SLOT_SAUCER, (bb_frames & 2) ? BB_WHITE : (ubig ? BB_PINK : BB_CYAN));
      } else {
        bb_spr_color(SLOT_SAUCER, ubig ? BB_PINK : BB_CYAN);
      }
    }
  } else {
    if (saucer_cd > 0) --saucer_cd;
    if (saucer_cd == 0) {
      spawn_saucer();
      saucer_cd = bb_rnd_range(saucer_spawn_min(wave), saucer_spawn_max(wave));
    }
  }
}

static void hyperspace(void) {
  unsigned char tries, i, ok;
  unsigned int nx, ny;
  bb_sfx(SFX_WARP);
  nx = bb_rnd16();
  ny = bb_rnd16();
  for (tries = 0; tries < 16; ++tries) {
    nx = bb_rnd16();
    ny = bb_rnd16();
    ok = 1;
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (!rsz[i]) continue;
      if (!far_enough(nx, ny, rx[i], ry[i], rock_rad(rsz[i]) + 5200)) {
        ok = 0;
        break;
      }
    }
    if (ok && uon && !far_enough(nx, ny, ux, uy, saucer_rad() + 6800)) ok = 0;
    if (ok) break;
  }
  sx = nx;
  sy = ny;
  svx = 0;
  svy = 0;
  if (bb_rnd() < 13) {
    kill_ship();
  }
}

static void maybe_drop_crystal(unsigned int x, unsigned int y, unsigned char sz, int pvx, int pvy) {
  unsigned char i, cnt = 0;
  if (sz <= 1) return;
  for (i = 0; i < MAX_CRYSTALS; ++i) if (crttl[i]) ++cnt;
  if (cnt >= MAX_CRYSTALS) return;
  if (bb_rnd() >= 85) return;
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (crttl[i]) continue;
    crx[i] = x;
    cry[i] = y;
    crvx[i] = (int)((long)pvx * 3 / 10);
    crvy[i] = (int)((long)pvy * 3 / 10);
    crttl[i] = CRYSTAL_TTL;
    return;
  }
}

static void render_shots_and_crystals(void) {
  unsigned char i, slot = 0, active_cr[MAX_CRYSTALS], ncr = 0;
  unsigned char active_es[MAX_ESHOTS], nes = 0;
  for (i = 0; i < MAX_SHOTS && slot < 4; ++i) {
    if (!bttl[i]) continue;
    bb_spr(shot_slots[slot++], SPR_SHOT, scr_x(bx[i]) - 2, scr_y(by[i]) - 2);
  }
  while (slot < 4) bb_spr_hide(shot_slots[slot++]);

  for (i = 0; i < MAX_ESHOTS; ++i) if (ettl[i]) active_es[nes++] = i;
  if (nes) {
    i = active_es[bb_frames % nes];
    bb_spr(SLOT_ESHOT, SPR_ESHOT, scr_x(ex[i]) - 2, scr_y(ey[i]) - 2);
  } else {
    bb_spr_hide(SLOT_ESHOT);
  }

  for (i = 0; i < MAX_CRYSTALS; ++i) if (crttl[i]) active_cr[ncr++] = i;
  if (ncr) {
    i = active_cr[bb_frames % ncr];
    if (crttl[i] > 75 || (bb_frames & 4)) {
      bb_spr(SLOT_CRYSTAL, SPR_CRYSTAL, scr_x(crx[i]) - 4, scr_y(cry[i]) - 4);
    } else {
      bb_spr_hide(SLOT_CRYSTAL);
    }
  } else {
    bb_spr_hide(SLOT_CRYSTAL);
  }
}

static void update_world(void) {
  unsigned char i, j, any = 0, sz, m;
  unsigned char spent[MAX_SHOTS];
  unsigned int x, y;
  int pvx, pvy;
  long nx, ny;

  /* move player shots */
  for (i = 0; i < MAX_SHOTS; ++i) {
    spent[i] = 0;
    if (!bttl[i]) continue;
    bx[i] += (unsigned int)bvx[i];
    by[i] += (unsigned int)bvy[i];
    if (--bttl[i] == 0) spent[i] = 1;
  }

  /* move enemy shots (do not wrap) */
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!ettl[i]) continue;
    nx = (long)ex[i] + evx[i];
    ny = (long)ey[i] + evy[i];
    if (nx < 0 || nx > 65535L || ny < 0 || ny > 65535L) {
      ettl[i] = 0;
    } else {
      ex[i] = (unsigned int)nx;
      ey[i] = (unsigned int)ny;
      --ettl[i];
    }
  }

  /* drift rocks */
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (!rsz[i]) continue;
    rx[i] += (unsigned int)rvx[i];
    ry[i] += (unsigned int)rvy[i];
    draw_rock(i);
  }

  /* saucer */
  fly_saucer();

  /* crystals */
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (!crttl[i]) continue;
    crx[i] += (unsigned int)crvx[i];
    cry[i] += (unsigned int)crvy[i];
    if (--crttl[i] == 0) continue;
    if (ship_alive && circle_hit(sx, sy, crx[i], cry[i], RAD_SHIP + RAD_CRYSTAL)) {
      crttl[i] = 0;
      bb_sfx(SFX_CRYSTAL);
      award(50);
    }
  }

  /* player shots vs rocks */
  for (j = 0; j < MAX_SHOTS; ++j) {
    if (!bttl[j] && !spent[j]) continue;
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (!rsz[i]) continue;
      if (!circle_hit(bx[j], by[j], rx[i], ry[i], rock_rad(rsz[i]))) continue;
      sz = rsz[i];
      x = rx[i];
      y = ry[i];
      pvx = rvx[i] + (bvx[j] >> 5);
      pvy = rvy[i] + (bvy[j] >> 5);
      erase_rock(i);
      rsz[i] = 0;
      bttl[j] = 0;
      spent[j] = 0;
      m = streak_mult();
      if (streak < 200) ++streak;
      bb_sfx(SFX_BOOM);
      award((unsigned int)(sz == 3 ? 2 : sz == 2 ? 5 : 10) * m);
      split_rock(x, y, sz, pvx, pvy);
      maybe_drop_crystal(x, y, sz, pvx, pvy);
      break;
    }
  }

  /* player shots vs saucer */
  if (uon) {
    for (j = 0; j < MAX_SHOTS; ++j) {
      if (!bttl[j] && !spent[j]) continue;
      if (!circle_hit(bx[j], by[j], ux, uy, saucer_rad())) continue;
      uon = 0;
      bb_spr_hide(SLOT_SAUCER);
      bttl[j] = 0;
      spent[j] = 0;
      m = streak_mult();
      if (streak < 200) ++streak;
      bb_sfx(SFX_BOOM);
      award((unsigned int)(ubig ? 20 : 100) * m);
      break;
    }
  }

  /* missed shots reset streak */
  for (j = 0; j < MAX_SHOTS; ++j) {
    if (spent[j]) {
      streak = 0;
      draw_hud();
    }
  }

  /* check wave clear */
  for (i = 0; i < MAX_ROCKS; ++i) if (rsz[i]) ++any;
  if (!any) {
    ++wave;
    start_wave();
  }

  /* heartbeat bass */
  if (beat_t > 0) --beat_t;
  if (beat_t == 0) {
    bb_sfx((beat_n++ & 1) ? SFX_BEAT_A : SFX_BEAT_B);
    beat_t = (unsigned char)(12 + (any > 20 ? 20 : any) * 2);
  }

  render_shots_and_crystals();
}

static void update_play(void) {
  unsigned char a8, i, sz;
  unsigned int x, y;
  int pvx, pvy;
  unsigned long v2;
  unsigned int sp;

  if (ship_alive) {
    if (bb_btn(BB_LEFT))  sang -= TURN_RATE;
    if (bb_btn(BB_RIGHT)) sang += TURN_RATE;
    a8 = (unsigned char)(((sang + 128) >> 8) - 64);

    if (bb_btn(BB_UP)) {
      svx += scale127(bb_cos(a8), THRUST_ACC);
      svy += scale127(bb_sin(a8), THRUST_ACC);
    }
    svx = apply_drag(svx);
    svy = apply_drag(svy);
    v2 = (unsigned long)((long)svx * svx + (long)svy * svy);
    if (v2 > (unsigned long)MAX_VEL * MAX_VEL) {
      sp = bb_isqrt(v2);
      if (sp > 0) {
        svx = (int)((long)svx * MAX_VEL / sp);
        svy = (int)((long)svy * MAX_VEL / sp);
      }
    }
    sx += (unsigned int)(svx >= 0 ? (svx + 2) >> 2 : -((-svx + 2) >> 2));
    sy += (unsigned int)(svy >= 0 ? (svy + 2) >> 2 : -((-svy + 2) >> 2));

    /* fire */
    if (fire_cd > 0) --fire_cd;
    if (bb_btn(BB_FIRE) && fire_cd == 0) {
      for (i = 0; i < MAX_SHOTS; ++i) {
        if (bttl[i]) continue;
        bttl[i] = BULLET_TTL;
        bx[i] = sx;
        by[i] = sy;
        bvx[i] = scale127(bb_cos(a8), BULLET_SPEED) + (int)((long)(svx >> 2) * 3 / 10);
        bvy[i] = scale127(bb_sin(a8), BULLET_SPEED) + (int)((long)(svy >> 2) * 3 / 10);
        fire_cd = FIRE_COOLDOWN;
        bb_sfx(SFX_FIRE);
        break;
      }
    }

    /* hyperspace */
    if (bb_btnp(BB_DOWN)) {
      hyperspace();
    }

    if (invuln > 0) --invuln;
  }

  update_world();

  /* hazards vs ship */
  if (ship_alive && invuln == 0) {
    /* saucer shots */
    for (i = 0; i < MAX_ESHOTS; ++i) {
      if (!ettl[i]) continue;
      if (circle_hit(sx, sy, ex[i], ey[i], RAD_SHIP)) {
        ettl[i] = 0;
        kill_ship();
        break;
      }
    }
  }
  if (ship_alive && invuln == 0) {
    /* rocks */
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (!rsz[i]) continue;
      if (circle_hit(sx, sy, rx[i], ry[i], rock_rad(rsz[i]) + RAD_SHIP)) {
        sz = rsz[i];
        x = rx[i];
        y = ry[i];
        pvx = rvx[i];
        pvy = rvy[i];
        erase_rock(i);
        rsz[i] = 0;
        split_rock(x, y, sz, pvx, pvy);
        kill_ship();
        break;
      }
    }
  }
  if (ship_alive && invuln == 0 && uon) {
    /* saucer */
    if (circle_hit(sx, sy, ux, uy, saucer_rad() + RAD_SHIP)) {
      uon = 0;
      bb_spr_hide(SLOT_SAUCER);
      kill_ship();
    }
  }

  if (ship_alive) {
    a8 = (unsigned char)(((sang + 128) >> 8) - 64);
    if (!invuln || (bb_frames & 2)) {
      bb_spr(SLOT_SHIP, (unsigned char)(SPR_SHIP_0 + (((unsigned char)(a8 + 8)) >> 4)),
             scr_x(sx) - 12, scr_y(sy) - 10);
      bb_spr_color(SLOT_SHIP, (bb_btn(BB_UP) && (bb_frames & 2)) ? BB_YELLOW : BB_WHITE);
    } else {
      bb_spr_hide(SLOT_SHIP);
    }
  }
}

static void update_dead(void) {
  unsigned char i, clear = 1;
  update_world();
  if (respawn_t > 0) {
    --respawn_t;
    return;
  }
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (!rsz[i]) continue;
    if (!far_enough(32768u, 32768u, rx[i], ry[i], SAFE_RAD)) {
      clear = 0;
      break;
    }
  }
  if (clear) {
    respawn_ship();
    state = STATE_PLAY;
  }
}

static void update_over(void) {
  if (over_t > 0) {
    --over_t;
  } else if (bb_btnp(BB_FIRE)) {
    start_game();
  }
}

static void init_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  if (in_bmp) { bb_textmode(); in_bmp = 0; }
  bb_room(ROOM_TITLE);
  bb_music(SONG_SPACE);
  if (best) {
    bb_text(14, 19, "BEST", BB_YELLOW);
    bb_num(19, 19, best, 5, BB_WHITE);
    bb_text(24, 19, "0", BB_WHITE);
  }
}

static void update_title(void) {
  bb_text(14, 21, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
  bb_spr(SLOT_SHIP, (unsigned char)(SPR_SHIP_0 + ((bb_frames >> 2) & 15)), 148, 72);
  if (bb_btnp(BB_FIRE)) start_game();
}

int main(void) {
  bb_init();
  state = STATE_TITLE;
  init_title();
  for (;;) {
    bb_frame();
    if (state == STATE_TITLE) update_title();
    else if (state == STATE_PLAY) update_play();
    else if (state == STATE_DEAD) update_dead();
    else update_over();
  }
}
