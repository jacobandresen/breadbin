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

#define STATE_TITLE  0
#define STATE_PLAY   1
#define STATE_DEAD   2
#define STATE_OVER   3

#define MAX_ROCKS    48
#define MAX_SHOTS    6
#define MAX_ESHOTS   2
#define MAX_CRYSTALS 3

/* Logical square field is 0..65535 (unsigned 16-bit wraparound) at 50 fps.
 * 1.0 field/sec = 65536 / 50 = 1310.72 pos-units/frame. */
#define TURN_RATE     751  /* 16-bit angle units/frame (~206.3 deg/s) */
#define THRUST_ACC    40   /* quarter-pos-units/frame^2 */
#define MAX_VEL       2621 /* quarter-pos-units/frame (0.500 field/s) */
#define BULLET_SPEED  887  /* pos-units/frame (~0.677 field/s) */
#define ESHOT_SPEED   501  /* pos-units/frame (~0.382 field/s) */
#define BULLET_TTL    42   /* 0.84 s at 50 fps */
#define FIRE_COOLDOWN 11   /* 0.22 s at 50 fps (~4.55 shots/s) */
#define SHIP_INVULN   125  /* 2.50 s */
#define RESPAWN_DELAY 80   /* 1.60 s */
#define OVER_DELAY    100  /* 2.00 s */
#define CRYSTAL_TTL   350  /* 7.00 s */
#define SAUCER_SPEED  173  /* pos-units/frame (~8.22 s crossing) */
#define SAUCER_TIME   411  /* 8.22 s */

/* Collision radii in 16-bit field units (65536 = 1.0 field side) */
#define RAD_LARGE    3855 /* diameter ~ 0.1176 */
#define RAD_MEDIUM   2120 /* diameter ~ 0.0647 */
#define RAD_SMALL    1060 /* diameter ~ 0.0324 */
#define RAD_SHIP     1060
#define RAD_CRYSTAL  867
#define RAD_SAUCER_L 1542
#define RAD_SAUCER_S 867
#define SAFE_RAD     10600 /* ~ 0.1617 */

/* Solid faceted glowing boulders (16x16, 12x12, 8x8) with carved craters for fast BB_FLIP blits */
static const unsigned char rock_lg[32] = {
  0x07, 0xc0, 0x1f, 0xf0, 0x7f, 0xfc, 0x7c, 0xfe, 0xf9, 0x7f, 0xfc,
  0xff, 0x7f, 0xfe, 0xff, 0xeb, 0xff, 0xdd, 0x7f, 0xef, 0x7f, 0xfe,
  0x3f, 0xfc, 0x1f, 0xf8, 0x0f, 0xf0, 0x07, 0xc0, 0x01, 0x80};
static const unsigned char rock_md[24] = {
  0x0e, 0x00, 0x3f, 0x80, 0x7b, 0xc0, 0xf7, 0xe0, 0xff, 0xe0, 0x7f, 0xc0,
  0xfe, 0xe0, 0xfd, 0xe0, 0x7f, 0xc0, 0x3f, 0x80, 0x0f, 0x00, 0x00, 0x00};
static const unsigned char rock_sm[8] = {0x1c, 0x3e, 0x6f, 0xfd,
                                         0xfe, 0x7e, 0x38, 0x00};

/* Octant atan lookup: round(atan(i/32) * 256 / (2*pi)) for i = 0..32 */
static const unsigned char shot_slots[4] = {SLOT_SHOT0, SLOT_SHOT1, SLOT_SHOT2,
                                            SLOT_SHOT3};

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
static unsigned char active_rocks[MAX_ROCKS], active_n, draw_cur, spr_vis;
static unsigned char rock_cap, ship_col;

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
  unsigned char h = (unsigned char)(x >> 8);
  return (int)h + (int)(h >> 2);
}

static int scr_y(unsigned int y) {
  unsigned char h = (unsigned char)(y >> 8);
  return 16 + (int)(h >> 1) + (int)(h >> 3) + (int)(h >> 4);
}

static int scale127(signed char c, int s) {
  if (s >= -255 && s <= 255) {
    int p = (int)c * s;
    if (p >= 0) return (p + 64) >> 7;
    return -((-p + 64) >> 7);
  }
  {
    int s2 = s >> 2;
    int p = (int)c * s2;
    if (p >= 0) return (p + 16) >> 5;
    return -((-p + 16) >> 5);
  }
}

static int apply_drag(int v) {
  if (v > 0) return v - ((((v << 3) - v) + 512) >> 10);
  if (v < 0) {
    int a = -v;
    return v + ((((a << 3) - a) + 512) >> 10);
  }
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
  unsigned int adx = (unsigned int)(dx < 0 ? -dx : dx);
  unsigned int ady = (unsigned int)(dy < 0 ? -dy : dy);
  int ax, ay, r;
  unsigned int d2, r2;
  if (adx > rad || ady > rad) return 0;
  ax = (int)(adx >> 5);
  ay = (int)(ady >> 5);
  r = (int)(rad >> 5);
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
  return (unsigned int)(ax * ax) + (unsigned int)(ay * ay) >
         (unsigned int)(r * r);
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

static const unsigned char coin_bmp[8] = {0x00, 0x3c, 0x7e, 0x66,
                                          0x66, 0x7e, 0x3c, 0x00};
static const unsigned char heart_bmp[8] = {0x00, 0x66, 0xff, 0xff,
                                           0x7e, 0x3c, 0x18, 0x00};
static const unsigned char blank_bmp[8] = {0x00, 0x00, 0x00, 0x00,
                                           0x00, 0x00, 0x00, 0x00};

static void bnum_u16(unsigned char cx, unsigned char cy, unsigned int n,
                     unsigned char digits) {
  static const unsigned int p10[5] = {10000u, 1000u, 100u, 10u, 1u};
  unsigned char i, k = (unsigned char)(5 - digits);
  for (i = k; i < 5; ++i) {
    unsigned char d = 0;
    unsigned int p = p10[i];
    while (n >= p) {
      n -= p;
      ++d;
    }
    bb_blit((int)(cx + i - k) << 3, (int)cy << 3,
            bb_tile_picture((unsigned char)(48 + d)), 1, 8);
  }
}

static void draw_hud(void) {
  unsigned char i;
  char b[3];
  if (!in_bmp) return;
  bb_pen(BB_COPY);
  bnum_u16(2, 0, score, 5);
  if (streak_mult() > 1) {
    b[0] = 'X';
    b[1] = (char)('0' + streak_mult());
    b[2] = 0;
    bb_btext(10, 0, b);
  } else {
    bb_btext(10, 0, "  ");
  }
  for (i = 0; i < 3; ++i)
    bb_blit((int)(35 + i) * 8, 0, i < lives ? heart_bmp : blank_bmp, 1, 8);
  bnum_u16(7, 24, wave, 2);
  bb_pen(BB_FLIP);
}

static void award(unsigned int pts_tens) {
  score += pts_tens;
  while (score >= next_extra) {
    if (lives < 99) ++lives;
    next_extra += 1000;
    bb_sfx(SFX_CRYSTAL);
  }
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_btext(7, 0, "0");
  bb_btext(1, 24, "LEVEL");
  bb_pen(BB_FLIP);
  draw_hud();
}

static const unsigned char *const rock_img[4] = {rock_sm, rock_sm, rock_md,
                                                 rock_lg};
static const unsigned char rock_wb[4] = {1, 1, 2, 2};
static const unsigned char rock_h[4] = {8, 8, 12, 16};
static const unsigned char rock_hw[4] = {4, 4, 6, 8};
static const unsigned char rock_maxc[4] = {39, 39, 38, 38};

static void blit_rock_at(unsigned char sz, unsigned char col, unsigned char y) {
  bb_blit((int)col << 3, (int)y, rock_img[sz], rock_wb[sz], rock_h[sz]);
}

static void erase_rock(unsigned char i) {
  if (rvis[i] && in_bmp) {
    blit_rock_at(rsz[i], rdx[i], rdy[i]);
    rvis[i] = 0;
  }
}

static unsigned char draw_rock(unsigned char i) {
  unsigned char sz = rsz[i], col, py;
  int px, y;
  if (!in_bmp || !sz) return 0;
  px = scr_x(rx[i]) - rock_hw[sz];
  y = scr_y(ry[i]) - rock_hw[sz];
  if (px < 0) px = 0;
  col = (unsigned char)(px >> 3);
  if (col > rock_maxc[sz]) col = rock_maxc[sz];
  if (y < 8)
    y = 8;
  else if (y > 184)
    y = 184;
  py = (unsigned char)(y & 0xfe);
  if (rvis[i] && col == rdx[i] && py == rdy[i]) return 0;
  if (rvis[i]) blit_rock_at(sz, rdx[i], rdy[i]);
  rdx[i] = col;
  rdy[i] = py;
  blit_rock_at(sz, col, py);
  rvis[i] = 1;
  return 1;
}

static void spawn_rock(unsigned int x, unsigned int y, unsigned char sz, int vx,
                       int vy) {
  unsigned char i;
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (rsz[i]) continue;
    rsz[i] = sz;
    rx[i] = x;
    ry[i] = y;
    rvx[i] = vx;
    rvy[i] = vy;
    rvis[i] = 0;
    if (i >= rock_cap) rock_cap = (unsigned char)(i + 1);
    draw_rock(i);
    return;
  }
}

static void random_rock_vel(unsigned char sz, unsigned char w, int *vx,
                            int *vy) {
  unsigned int smin, smax, sp;
  unsigned char dir;
  if (sz == 3) {
    smin = 50;
    smax = 104;
  } else if (sz == 2) {
    smin = 87;
    smax = 183;
  } else {
    smin = 154;
    smax = 289;
  }
  sp = bb_rnd_range(smin, smax);
  sp = (unsigned int)((unsigned long)sp * wave_pace_pct(w) / 100);
  dir = bb_rnd();
  *vx = scale127(bb_cos(dir), (int)sp);
  *vy = scale127(bb_sin(dir), (int)sp);
}

static void split_rock(unsigned int x, unsigned int y, unsigned char sz,
                       int pvx, int pvy) {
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
  bb_bitmap(BB_LIGHTBLUE, BB_BLACK);
  bb_ink(0, 0, 14, 1, BB_YELLOW, BB_BLACK);
  bb_ink(14, 0, 16, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(30, 0, 10, 1, BB_RED, BB_BLACK);
  bb_ink(0, 1, 40, 12, BB_PURPLE, BB_BLACK);
  bb_ink(0, 13, 40, 11, BB_LIGHTBLUE, BB_BLACK);
  bb_ink(0, 24, 12, 1, BB_LIGHTGREY, BB_BLACK);
  bb_pen(BB_DRAW);
  for (i = 0; i < 42; ++i) {
    bb_plot((int)((i * 53 + 17) % 316), 14 + (int)((i * 37 + 11) % 176));
  }
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_btext(7, 0, "0");
  bb_btext(1, 24, "LEVEL");
  bb_pen(BB_FLIP);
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
  rock_cap = 0;
  if (!in_bmp) setup_bitmap();
  bb_music((unsigned char)((wave - 1) % 3));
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
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_btext(7, 0, "0");
  bb_btext(1, 24, "LEVEL");
  bb_pen(BB_FLIP);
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
  spr_vis = 0;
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
        bb_spr_color(SLOT_SAUCER,
                     (bb_frames & 2) ? BB_WHITE : (ubig ? BB_PINK : BB_CYAN));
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

static void maybe_drop_crystal(unsigned int x, unsigned int y, unsigned char sz,
                               int pvx, int pvy) {
  unsigned char i, cnt = 0;
  if (sz <= 1) return;
  for (i = 0; i < MAX_CRYSTALS; ++i)
    if (crttl[i]) ++cnt;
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

static void hide_slot(unsigned char s) {
  unsigned char bit = (unsigned char)(1u << s);
  if (spr_vis & bit) {
    bb_spr_hide(s);
    spr_vis &= (unsigned char)~bit;
  }
}

static void render_shots_and_crystals(void) {
  unsigned char i, slot = 0, active_cr[MAX_CRYSTALS], ncr = 0;
  unsigned char active_es[MAX_ESHOTS], nes = 0, s;
  for (i = 0; i < MAX_SHOTS && slot < 4; ++i) {
    if (!bttl[i]) continue;
    s = shot_slots[slot++];
    bb_spr(s, SPR_SHOT, scr_x(bx[i]) - 2, scr_y(by[i]) - 2);
    spr_vis |= (unsigned char)(1u << s);
  }
  while (slot < 4) hide_slot(shot_slots[slot++]);

  for (i = 0; i < MAX_ESHOTS; ++i)
    if (ettl[i]) active_es[nes++] = i;
  if (nes) {
    i = active_es[bb_frames % nes];
    bb_spr(SLOT_ESHOT, SPR_ESHOT, scr_x(ex[i]) - 2, scr_y(ey[i]) - 2);
    spr_vis |= (unsigned char)(1u << SLOT_ESHOT);
  } else {
    hide_slot(SLOT_ESHOT);
  }

  for (i = 0; i < MAX_CRYSTALS; ++i)
    if (crttl[i]) active_cr[ncr++] = i;
  if (ncr) {
    i = active_cr[bb_frames % ncr];
    if (crttl[i] > 75 || (bb_frames & 4)) {
      bb_spr(SLOT_CRYSTAL, SPR_CRYSTAL, scr_x(crx[i]) - 4, scr_y(cry[i]) - 4);
      spr_vis |= (unsigned char)(1u << SLOT_CRYSTAL);
    } else {
      hide_slot(SLOT_CRYSTAL);
    }
  } else {
    hide_slot(SLOT_CRYSTAL);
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

  /* drift rocks (physics 50 fps; bounded round-robin blit budget for 50 fps) */
  active_n = 0;
#ifdef BB_TEST
  rock_cap = MAX_ROCKS;
#endif
  for (i = 0; i < rock_cap; ++i) {
    if (!rsz[i]) continue;
    active_rocks[active_n++] = i;
    rx[i] += (unsigned int)rvx[i];
    ry[i] += (unsigned int)rvy[i];
    if (!rvis[i]) draw_rock(i);
  }
  while (rock_cap > 0 && !rsz[rock_cap - 1]) --rock_cap;
  if (active_n) {
    unsigned char k, budget = 1;
    if (draw_cur >= active_n) draw_cur = 0;
    for (k = 0; k < active_n && budget; ++k) {
      if (draw_rock(active_rocks[draw_cur])) --budget;
      if (++draw_cur >= active_n) draw_cur = 0;
    }
  }
  any = active_n;

  /* saucer */
  fly_saucer();

  /* crystals */
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (!crttl[i]) continue;
    crx[i] += (unsigned int)crvx[i];
    cry[i] += (unsigned int)crvy[i];
    if (--crttl[i] == 0) continue;
    if (ship_alive &&
        circle_hit(sx, sy, crx[i], cry[i], RAD_SHIP + RAD_CRYSTAL)) {
      crttl[i] = 0;
      bb_sfx(SFX_CRYSTAL);
      award(50);
    }
  }

  /* player shots vs rocks (iterate only active rocks!) */
  for (j = 0; j < MAX_SHOTS; ++j) {
    unsigned int jx, jy;
    unsigned char k;
    if (!bttl[j] && !spent[j]) continue;
    jx = bx[j];
    jy = by[j];
    for (k = 0; k < active_n; ++k) {
      i = active_rocks[k];
      if (!rsz[i]) continue;
      if ((unsigned int)(jx - rx[i] + 4096u) > 8192u) continue;
      if ((unsigned int)(jy - ry[i] + 4096u) > 8192u) continue;
      if (!circle_hit(jx, jy, rx[i], ry[i], rock_rad(rsz[i]))) continue;
      sz = rsz[i];
      x = rx[i];
      y = ry[i];
      pvx = rvx[i] + (bvx[j] >> 5);
      pvy = rvy[i] + (bvy[j] >> 5);
      erase_rock(i);
      rsz[i] = 0;
      --any;
      bttl[j] = 0;
      spent[j] = 0;
      m = streak_mult();
      if (streak < 200) ++streak;
      bb_sfx(SFX_BOOM);
      award((unsigned int)(sz == 3 ? 2 : sz == 2 ? 5 : 10) * m);
      if (sz > 1) any += 2;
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
    if (spent[j] && streak) {
      streak = 0;
      draw_hud();
    }
  }

  /* check wave clear */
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
  unsigned int sp;

  if (ship_alive) {
    if (bb_btn(BB_LEFT)) sang -= TURN_RATE;
    if (bb_btn(BB_RIGHT)) sang += TURN_RATE;
    a8 = (unsigned char)(((sang + 128) >> 8) - 64);

    if (bb_btn(BB_UP)) {
      svx += scale127(bb_cos(a8), THRUST_ACC);
      svy += scale127(bb_sin(a8), THRUST_ACC);
    }
    if (svx) svx = apply_drag(svx);
    if (svy) svy = apply_drag(svy);
    if (svx <= -1850 || svx >= 1850 || svy <= -1850 || svy >= 1850) {
      int ax = svx >> 4;
      int ay = svy >> 4;
      unsigned int d2 = (unsigned int)(ax * ax) + (unsigned int)(ay * ay);
      if (d2 > 26843u) {
        sp = bb_isqrt((unsigned long)d2);
        if (sp > 0) {
          svx = (int)((long)svx * 164 / sp);
          svy = (int)((long)svy * 164 / sp);
        }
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
        bvx[i] =
          scale127(bb_cos(a8), BULLET_SPEED) + (int)((long)(svx >> 2) * 3 / 10);
        bvy[i] =
          scale127(bb_sin(a8), BULLET_SPEED) + (int)((long)(svy >> 2) * 3 / 10);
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
    /* rocks (iterate only active rocks!) */
    unsigned char k;
    for (k = 0; k < active_n; ++k) {
      i = active_rocks[k];
      if (!rsz[i]) continue;
      if ((unsigned int)(sx - rx[i] + 5120u) > 10240u) continue;
      if ((unsigned int)(sy - ry[i] + 5120u) > 10240u) continue;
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
    unsigned char sc;
    a8 = (unsigned char)(((sang + 128) >> 8) - 64);
    if (!invuln || (bb_frames & 2)) {
      bb_spr(SLOT_SHIP,
             (unsigned char)(SPR_SHIP_0 + (((unsigned char)(a8 + 8)) >> 4)),
             scr_x(sx) - 12, scr_y(sy) - 10);
      sc = (bb_btn(BB_UP) && (bb_frames & 2)) ? BB_YELLOW : BB_WHITE;
      if (sc != ship_col) {
        ship_col = sc;
        bb_spr_color(SLOT_SHIP, sc);
      }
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
  spr_vis = 0;
  if (in_bmp) {
    bb_textmode();
    in_bmp = 0;
  }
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
  bb_spr(SLOT_SHIP, (unsigned char)(SPR_SHIP_0 + ((bb_frames >> 2) & 15)), 148,
         72);
  if (bb_btnp(BB_FIRE)) start_game();
}

int main(void) {
  bb_init();
  state = STATE_TITLE;
  init_title();
  for (;;) {
    bb_frame();
    if (state == STATE_TITLE)
      update_title();
    else if (state == STATE_PLAY)
      update_play();
    else if (state == STATE_DEAD)
      update_dead();
    else
      update_over();
  }
}
