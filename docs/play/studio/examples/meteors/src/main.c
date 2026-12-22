/* Meteors - thrust, spin and split asteroids in C64 bitmap mode + 16 rotated
 * ship sprites.
 *
 *   left/right  rotate      up    thrust
 *   fire        shoot       down  hyperspace
 *
 * Rocks are blitted with BB_FLIP (30x faster than plotting), keeping a full
 * field of rocks + ship + saucer + shots + crystals at 50 fps on a 1 MHz 6502. */

#include <string.h>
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

enum { STATE_TITLE, STATE_PLAY, STATE_DEAD, STATE_OVER };

#define MAX_ROCKS    48
#define MAX_SHOTS    6
#define MAX_ESHOTS   2
#define MAX_CRYSTALS 3

/* Logical square field is 0..65535 (unsigned 16-bit wraparound) at 50 fps.
 * 1.0 field/sec = 65536 / 50 = 1310.72 pos-units/frame. */
#define TURN_RATE     751 /* 16-bit angle units/frame (~206.3 deg/s) */
#define THRUST_ACC    40  /* quarter-pos-units/frame^2 */
#define BULLET_SPEED  887 /* pos-units/frame (~0.677 field/s) */
#define ESHOT_SPEED   501 /* pos-units/frame (~0.382 field/s) */
#define BULLET_TTL    42  /* 0.84 s at 50 fps */
#define FIRE_COOLDOWN 11  /* 0.22 s at 50 fps (~4.55 shots/s) */
#define SHIP_INVULN   125 /* 2.50 s */
#define RESPAWN_DELAY 80  /* 1.60 s */
#define OVER_DELAY    100 /* 2.00 s */
#define CRYSTAL_TTL   350 /* 7.00 s */
#define SAUCER_SPEED  173 /* pos-units/frame (~8.22 s crossing) */
#define SAUCER_TIME   411 /* 8.22 s */

/* Collision radii in 16-bit field units (65536 = 1.0 field side) */
#define RAD_SHIP     1060
#define RAD_CRYSTAL  867
#define RAD_SAUCER_L 1542
#define RAD_SAUCER_S 867
#define SAFE_RAD     10600 /* ~ 0.1617 */

/* The rocks: lumpy, cratered, dithered away from the light. As big as they are hit: a radius on this field, wider than
 * it is high, is an ellipse. Two large ones, 40 x 22 pixels, a middling one of 20 x 12 and a small one of 10 x 7. */
static const unsigned char rock_lg_a[110] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xff, 0xf0, 0x00, 0x00, 0x7f, 0xff,
  0xfc, 0x00, 0x01, 0xff, 0xff, 0xfe, 0x00, 0x03, 0xff, 0xff, 0x83, 0x00, 0x03,
  0xff, 0xff, 0xbb, 0x80, 0x07, 0x80, 0xff, 0x83, 0x80, 0x07, 0x00, 0x7f, 0xff,
  0xe0, 0x07, 0x3e, 0x7f, 0xff, 0xf0, 0x0f, 0x1c, 0x7f, 0xff, 0xdc, 0x0f, 0x80,
  0xff, 0xfe, 0xae, 0x1f, 0xff, 0xfc, 0x07, 0x57, 0x3f, 0xff, 0xf8, 0x03, 0xab,
  0x3f, 0xff, 0xf9, 0xf3, 0x57, 0x3f, 0xf8, 0xf8, 0xe2, 0xae, 0x3f, 0xf7, 0x7c,
  0x05, 0x5c, 0x3f, 0xf8, 0xbe, 0xaa, 0xf0, 0x0f, 0xfd, 0x55, 0x57, 0x80, 0x03,
  0xea, 0xaa, 0xac, 0x00, 0x00, 0x0f, 0xd5, 0xf0, 0x00, 0x00, 0x00, 0x1e, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const unsigned char rock_lg_b[110] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x00, 0x7f, 0xff,
  0x00, 0x00, 0x01, 0xff, 0xff, 0xf8, 0x00, 0x03, 0xff, 0xfc, 0x1f, 0xe0, 0x07,
  0xff, 0xf0, 0x07, 0xf8, 0x0f, 0xff, 0xe0, 0x03, 0xfc, 0x1f, 0xff, 0xe3, 0xe3,
  0xfe, 0x3f, 0xff, 0xe3, 0xe3, 0xfe, 0x3f, 0xff, 0xf0, 0x07, 0xd6, 0x3f, 0xff,
  0xfc, 0x1e, 0xae, 0x1f, 0xe0, 0xff, 0xff, 0x5c, 0x1f, 0xc0, 0x7f, 0xfe, 0xac,
  0x0f, 0xdf, 0x7f, 0xfd, 0x58, 0x07, 0xce, 0x7f, 0xc0, 0xb0, 0x03, 0xe0, 0xff,
  0xd5, 0x70, 0x03, 0xff, 0xfa, 0x80, 0xe0, 0x01, 0xff, 0xf5, 0x55, 0x80, 0x00,
  0xea, 0xaa, 0xbe, 0x00, 0x00, 0xd5, 0x57, 0xc0, 0x00, 0x00, 0x3a, 0xbc, 0x00,
  0x00, 0x00, 0x07, 0x80, 0x00, 0x00};
static const unsigned char rock_md[36] = {
  0x00, 0xf0, 0x00, 0x07, 0xfc, 0x00, 0x1f, 0xfe, 0x00, 0x38, 0x3f, 0x80,
  0x3b, 0xbf, 0xe0, 0x38, 0x3f, 0x50, 0x3f, 0xf1, 0xb0, 0x3f, 0xee, 0x60,
  0x3f, 0xf0, 0xc0, 0x3f, 0x55, 0x00, 0x1a, 0xae, 0x00, 0x00, 0x00, 0x00};
static const unsigned char rock_sm[14] = {0x1e, 0x00, 0x3f, 0x00, 0x7f,
                                          0x80, 0x75, 0x40, 0xff, 0xc0,
                                          0x75, 0x80, 0x0c, 0x00};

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
static unsigned char rock_cap; /* no rock from here on */
static unsigned char active_rocks[MAX_ROCKS], active_n, draw_cur;
static unsigned char near_x[MAX_ROCKS], near_y[MAX_ROCKS]; /* of the active */

/* By size: none, small, medium and large */
static const unsigned int rock_rad[4] = {0, 1060, 2120, 3855};
static const unsigned int rock_slow[4] = {0, 154, 87, 50};
static const unsigned int rock_fast[4] = {0, 289, 183, 104};
static const unsigned char rock_pts[4] = {0, 10, 5, 2};

/* saucer */
static unsigned int ux, uy, utimer, saucer_cd;
static int uvx;
static unsigned char uon, ubig, ufire_t, uwave_t;

/* crystals */
static unsigned int crx[MAX_CRYSTALS], cry[MAX_CRYSTALS], crttl[MAX_CRYSTALS];
static int crvx[MAX_CRYSTALS], crvy[MAX_CRYSTALS];

/* session */
static unsigned int score, best, next_extra;
static unsigned char state, lives, wave, streak, beat_t, beat_n;

static int scr_x(unsigned int x) {
  unsigned char h = x >> 8;
  return (int)h + (int)(h >> 2);
}

static int scr_y(unsigned int y) {
  unsigned char h = y >> 8;
  return 16 + (int)(h >> 1) + (int)(h >> 3) + (int)(h >> 4);
}

/* c * s / 127, rounded; bb_sin and bb_cos give c. Small ones are quick. */
static int scale127(signed char c, int s) {
  int p;
  if (s > 255) return scale127(c, s >> 2) << 2;
  p = c * s;
  return p < 0 ? -((64 - p) >> 7) : (p + 64) >> 7;
}

/* 7/1024 of the speed goes each frame. */
static int apply_drag(int v) {
  static unsigned int a;
  a = bb_abs(v);
  a = (a << 3) - a + 512;
  a = (unsigned char)(a >> 8) >> 2;
  return v > 0 ? v - a : v + a;
}

static unsigned int saucer_rad(void) {
  return ubig ? RAD_SAUCER_L : RAD_SAUCER_S;
}

/* Is the way from 1 to 2, round the edges, at most `rad`? The far sides are
 * told apart first: that is quick. */
static unsigned char circle_hit(unsigned int x1, unsigned int y1,
                                unsigned int x2, unsigned int y2,
                                unsigned int rad) {
  unsigned int dx = x1 - x2, dy = y1 - y2;
  if (dx > 32767u) dx = -dx;
  if (dy > 32767u) dy = -dy;
  if (dx > rad || dy > rad) return 0;
  dx >>= 6;
  dy >>= 6;
  rad >>= 6;
  return dx * dx + dy * dy <= rad * rad;
}

/* No rock lies within `gap` of a rock's edge from here. */
static unsigned char clear_at(unsigned int x, unsigned int y,
                              unsigned int gap) {
  unsigned char i;
  for (i = 0; i < MAX_ROCKS; ++i)
    if (rsz[i] && circle_hit(x, y, rx[i], ry[i], rock_rad[rsz[i]] + gap))
      return 0;
  return 1;
}

static unsigned char streak_mult(void) {
  return streak >= 15 ? 4 : 1 + streak / 5;
}

static unsigned char wave_pace_pct(unsigned char w) {
  return w < 2 ? 65 : w == 2 ? 85 : 100;
}

/* How hard the saucers of a wave are, 0 to 6. */
static unsigned char saucer_level(unsigned char w) {
  return w > 7 ? 6 : w ? w - 1 : 0;
}

static unsigned int saucer_spawn_min(unsigned char w) {
  return 450 - saucer_level(w) * 30;
}

static unsigned int saucer_spawn_max(unsigned char w) {
  return 900 - saucer_level(w) * 60;
}

static unsigned char saucer_fire_cd(unsigned char w) {
  unsigned char cd = 70 - saucer_level(w) * 6;
  return cd < 35 ? 35 : cd;
}

static const unsigned char coin_bmp[8] = {0x00, 0x38, 0x7c, 0x74,
                                          0x74, 0x7c, 0x38, 0x00};
static const unsigned char heart_bmp[8] = {0x00, 0x6c, 0xfe, 0xfe,
                                           0x7c, 0x38, 0x10, 0x00};
static unsigned char hud_score[6], hud_mult, hud_lives; /* what it shows */

/* n times 10 at the top left; only the figures that are new. */
static void show_score(unsigned int n) {
  static const unsigned int p10[5] = {10000u, 1000u, 100u, 10u, 1u};
  unsigned char i, k = 0, d, c;
  for (i = 0; i < 6 + 5; ++i) {
    c = 32;
    if (i < 5) {
      d = 48;
      while (n >= p10[i]) {
        n -= p10[i];
        ++d;
      }
      if (d == 48 && !k && i < 4) continue;
      c = d;
      if (d == 48 && !k) c = 48;
    } else if (i == 5 && hud_score[0] != 48)
      c = 48;
    if (k == 6) return;
    if (hud_score[k] != c) {
      hud_score[k] = c;
      bb_blit((int)(3 + k) << 3, 0, bb_tile_picture(c), 1, 8);
    }
    ++k;
  }
}

static void draw_hud(void) {
  unsigned char i, m;
  bb_pen(BB_COPY);
  show_score(score);
  m = streak_mult();
  if (m != hud_mult) {
    hud_mult = m;
    bb_blit(80, 0, bb_tile_picture(m > 1 ? 24 : 32), 1, 8);
    bb_blit(88, 0, bb_tile_picture(m > 1 ? 48 + m : 32), 1, 8);
  }
  if (lives != hud_lives) {
    hud_lives = lives;
    for (i = 0; i < 3; ++i)
      bb_blit(280 + i * 8, 0, i < lives ? heart_bmp : bb_tile_picture(32), 1,
              8);
  }
  bb_pen(BB_FLIP);
}

/* The level, bottom left, while no rock lies over it. */
static void draw_level(void) {
  bb_pen(BB_COPY);
  bb_btext(1, 24, "LEVEL");
  bb_bscore(7, 24, wave, 2);
  bb_pen(BB_FLIP);
}

static void award(unsigned int tens) {
  score += tens;
  while (score >= next_extra) {
    if (lives < 99) ++lives;
    next_extra += 1000;
    bb_sfx(SFX_CRYSTAL);
  }
  draw_hud();
}

/* The player shot something. */
static void shot_down(unsigned char tens) {
  unsigned int pts = tens * streak_mult();
  if (streak < 200) ++streak;
  bb_sfx(SFX_BOOM);
  award(pts);
}

/* A rock moves by 2 pixels, a byte is 8: so each is kept 4 times, a byte wider, moved 0, 2, 4 and 6 to the right. */
#define LG_SIZE (6 * 22)
#define MD_SIZE (4 * 12)
#define SM_SIZE (3 * 7)
static unsigned char moved_lg[2][4][LG_SIZE], moved_md[4][MD_SIZE],
  moved_sm[4][SM_SIZE];
static const unsigned char rock_wb[4] = {3, 3, 4, 6};
static const unsigned char rock_h[4] = {7, 7, 12, 22};
static const unsigned char rock_hw[4] = {5, 5, 10, 20};
static const unsigned char rock_ink[4] = {BB_PURPLE, BB_LIGHTBLUE, BB_PURPLE,
                                          BB_LIGHTBLUE};

static void move_rock(const unsigned char *from, unsigned char *to,
                      unsigned char wb, unsigned char h) {
  unsigned char k, x, y, b, carry;
  const unsigned char *last = to;
  for (y = 0; y < h; ++y) {
    for (x = 1; x < wb; ++x) *to++ = *from++;
    *to++ = 0;
  }
  for (k = 1; k < 4; ++k)
    for (y = 0; y < h; ++y)
      for (x = carry = 0; x < wb; ++x) {
        b = *last++;
        *to++ = carry | (b >> 2);
        carry = b << 6;
      }
}

static void make_rocks(void) {
  move_rock(rock_lg_a, moved_lg[0][0], 6, 22);
  move_rock(rock_lg_b, moved_lg[1][0], 6, 22);
  move_rock(rock_md, moved_md[0], 4, 12);
  move_rock(rock_sm, moved_sm[0], 3, 7);
}

/* Give the cells of rock i a colour: all but the line with the level. */
static void ink_rock(unsigned char i, unsigned char ink) {
  unsigned char cx = rdx[i] >> 2, cy = rdy[i] >> 3, w = rock_wb[rsz[i]],
                end = ((unsigned char)(rdy[i] + rock_h[rsz[i]] - 1) >> 3) + 1;
  if (cx + w > 40) w = 40 - cx;
  if (end > 24) end = 24;
  if (cy < end) bb_ink(cx, cy, w, end - cy, ink, BB_BLACK);
}

/* Flip rock i in or out. */
static void blit_rock(unsigned char i) {
  unsigned char sz = rsz[i], k = rdx[i] & 3;
  bb_blit((int)(rdx[i] >> 2) << 3, rdy[i],
          sz == 3   ? moved_lg[i & 1][k]
          : sz == 2 ? moved_md[k]
                    : moved_sm[k],
          rock_wb[sz], rock_h[sz]);
}

static void erase_rock(unsigned char i) {
  unsigned char j;
  if (!rvis[i]) return;
  blit_rock(i);
  ink_rock(i, BB_BLUE);
  rvis[i] = 0;
  /* the rocks it lay over get their colour back */
  for (j = 0; j < rock_cap; ++j)
    if (rvis[j] && (unsigned char)(rdx[j] - rdx[i] + 24) < 48 &&
        (unsigned char)(rdy[j] - rdy[i] + 28) < 56)
      ink_rock(j, rock_ink[j & 3]);
}

static unsigned char draw_rock(unsigned char i) {
  unsigned char sz = rsz[i], col, py;
  int px, y;
  px = scr_x(rx[i]) - rock_hw[sz];
  y = scr_y(ry[i]) - (rock_h[sz] >> 1);
  if (px < 0) px = 0;
  if (px > 320 - 2 * rock_hw[sz]) px = 320 - 2 * rock_hw[sz];
  col = px >> 1;
  if (y < 10) y = 10;
  if (y > 199 - rock_h[sz]) y = 199 - rock_h[sz];
  py = y & 0xfe;
  if (rvis[i] && col == rdx[i] && py == rdy[i]) return 0;
  if (rvis[i] && !((rdx[i] ^ col) & 0xfc) && !((rdy[i] ^ py) & 0xf8) &&
      !((unsigned char)((rdy[i] + rock_h[sz] - 1) ^ (py + rock_h[sz] - 1)) &
        0xf8)) {
    blit_rock(i); /* it stays in its cells: their colour is right */
    rdx[i] = col;
    rdy[i] = py;
    blit_rock(i);
    return 1;
  }
  erase_rock(i);
  rdx[i] = col;
  rdy[i] = py;
  blit_rock(i);
  ink_rock(i, rock_ink[i & 3]);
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
    if (i >= rock_cap) rock_cap = i + 1;
    draw_rock(i);
    return;
  }
}

/* A rock's speed on this wave, for its size. */
static unsigned int rock_speed(unsigned char sz) {
  return (
    unsigned int)((unsigned long)bb_rnd_range(rock_slow[sz], rock_fast[sz]) *
                  wave_pace_pct(wave) / 100);
}

/* Rock i breaks: two smaller ones fly apart. */
static void split_rock(unsigned char i, int pvx, int pvy) {
  unsigned char k, sz = rsz[i] - 1, dir = bb_rnd();
  unsigned int x = rx[i], y = ry[i], kick;
  erase_rock(i);
  rsz[i] = 0;
  if (!sz) return;
  for (k = 0; k < 2; ++k, dir += 128) {
    kick = rock_speed(sz) * 3 / 5;
    spawn_rock(x + scale127(bb_cos(dir), 580), y + scale127(bb_sin(dir), 580),
               sz, pvx + scale127(bb_cos(dir), kick),
               pvy + scale127(bb_sin(dir), kick));
  }
}

/* A cloud of thin dashes, 25 columns wide: its middle is column cx, line y. */
static void nebula(unsigned char cx, unsigned char y) {
  static const unsigned char half[12] = {12, 12, 12, 12, 11, 11,
                                         10, 9,  8,  7,  5,  2};
  static unsigned char dash[25];
  unsigned char k, w;
  for (k = 0; k < 12; ++k) {
    memset(dash, k & 1 ? 0x22 : 0x88, 25);
    w = half[k];
    bb_blit(((int)cx - w) << 3, y - 4 * k, dash, w + w + 1, 1);
    bb_blit(((int)cx - w) << 3, y + 4 * k, dash, w + w + 1, 1);
  }
}

static void setup_bitmap(void) {
  unsigned char i;
  bb_bitmap(BB_LIGHTBLUE, BB_BLACK);
  bb_ink(0, 0, 14, 1, BB_YELLOW, BB_BLACK);
  bb_ink(3, 0, 6, 1, BB_WHITE, BB_BLACK);
  bb_ink(30, 0, 10, 1, BB_RED, BB_BLACK);
  bb_ink(0, 1, 40, 23, BB_BLUE, BB_BLACK);
  bb_ink(0, 24, 12, 1, BB_LIGHTGREY, BB_BLACK);
  bb_pen(BB_DRAW);
  nebula(12, 66);
  nebula(27, 136);
  for (i = 0; i < 42; ++i)
    bb_plot((i * 53 + 17) % 316, 14 + (i * 37 + 11) % 176);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  memset(hud_score, 32, sizeof hud_score);
  hud_mult = 1;
  hud_lives = 0;
  draw_hud();
}

static void start_wave(void) {
  unsigned char i, n = wave > 12 ? 14 : 2 + wave, dir;
  unsigned int x, y, speed;
  for (i = 0; i < MAX_ROCKS; ++i) {
    erase_rock(i);
    rsz[i] = 0;
  }
  rock_cap = 0;
  bb_music((wave - 1) % 3);
  draw_level();
  while (n--) {
    do {
      x = bb_rnd16();
      y = bb_rnd16();
    } while (circle_hit(x, y, sx, sy, SAFE_RAD));
    dir = bb_rnd();
    speed = rock_speed(3);
    spawn_rock(x, y, 3, scale127(bb_cos(dir), speed),
               scale127(bb_sin(dir), speed));
  }
  beat_t = 30;
}

static void respawn_ship(void) {
  sx = sy = 32768u;
  svx = svy = 0;
  sang = 0;
  invuln = SHIP_INVULN;
  fire_cd = 0;
  ship_alive = 1;
  state = STATE_PLAY;
}

static void start_game(void) {
  score = 0;
  next_extra = 1000;
  lives = 3;
  wave = 1;
  streak = uon = 0;
  memset(bttl, 0, sizeof bttl);
  memset(ettl, 0, sizeof ettl);
  memset(crttl, 0, sizeof crttl);
  memset(rvis, 0, sizeof rvis);
  bb_spr_all_hide();
  saucer_cd = bb_rnd_range(saucer_spawn_min(1), saucer_spawn_max(1));
  setup_bitmap();
  respawn_ship();
  start_wave();
}

static void kill_ship(void) {
  if (!ship_alive) return;
  ship_alive = streak = 0;
  bb_spr_hide(SLOT_SHIP);
  bb_sfx(SFX_BOOM);
  --lives;
  draw_hud();
  if (lives) {
    state = STATE_DEAD;
    respawn_t = RESPAWN_DELAY;
    return;
  }
  if (score > best) best = score;
  state = STATE_OVER;
  over_t = OVER_DELAY;
  bb_btext(15, 11, "GAME  OVER");
  bb_btext(14, 14, "PRESS  FIRE");
}

/* From 5000 points on more and more of them are small. */
static void spawn_saucer(void) {
  unsigned char pct = wave > 9 ? 75 : 28 + wave * 5, from_left = bb_rnd() & 1;
  ubig = score < 500 || bb_rnd() * 100u >= pct * 256u;
  ux = from_left ? 0 : 65535u;
  uy = 4096 + bb_rnd() * 224u;
  uvx = from_left ? SAUCER_SPEED : -SAUCER_SPEED;
  utimer = SAUCER_TIME;
  ufire_t = saucer_fire_cd(wave) >> 1;
  uwave_t = 0;
  uon = 1;
}

/* A large saucer aims badly, a small one well. */
static void saucer_fire(void) {
  unsigned char i, a;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (ettl[i]) continue;
    a = bb_atan2((int)(((long)sy - uy) >> 2), (int)(((long)sx - ux) >> 2));
    a += ubig ? bb_rnd() % 27 - 13 : bb_rnd() % 3 - 1;
    ex[i] = ux;
    ey[i] = uy;
    evx[i] = scale127(bb_cos(a), ESHOT_SPEED);
    evy[i] = scale127(bb_sin(a), ESHOT_SPEED);
    ettl[i] = BULLET_TTL;
    bb_sfx(SFX_FIRE);
    return;
  }
}

static void remove_saucer(void) {
  uon = 0;
  bb_spr_hide(SLOT_SAUCER);
}

static void fly_saucer(void) {
  if (!uon) {
    if (saucer_cd && --saucer_cd) return;
    spawn_saucer();
    saucer_cd = bb_rnd_range(saucer_spawn_min(wave), saucer_spawn_max(wave));
    return;
  }
  if (--utimer == 0) {
    remove_saucer();
    return;
  }
  ux += uvx;
  uwave_t += 4;
  uy += bb_sin(uwave_t) >> 1;
  if (ufire_t) --ufire_t;
  if (!ufire_t && ship_alive) {
    saucer_fire();
    ufire_t = saucer_fire_cd(wave);
  }
  bb_spr(SLOT_SAUCER, SPR_SAUCER, scr_x(ux) - 10, scr_y(uy) - 6);
  bb_spr_color(SLOT_SAUCER, ufire_t < 16 && bb_frames & 2 ? BB_WHITE
                            : ubig                        ? BB_ORANGE
                                                          : BB_PINK);
}

/* To a place with nothing near, if one is found; one jump in twenty kills. */
static void hyperspace(void) {
  unsigned char tries = 16;
  bb_sfx(SFX_WARP);
  do {
    sx = bb_rnd16();
    sy = bb_rnd16();
  } while (--tries &&
           (!clear_at(sx, sy, 5200) ||
            (uon && circle_hit(sx, sy, ux, uy, saucer_rad() + 6800))));
  svx = svy = 0;
  if (bb_rnd() < 13) kill_ship();
}

/* A rock of size sz broke at x, y: one in three leaves a crystal. */
static void maybe_drop_crystal(unsigned int x, unsigned int y, unsigned char sz,
                               int pvx, int pvy) {
  unsigned char i;
  if (sz < 2 || bb_rnd() >= 85) return;
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (crttl[i]) continue;
    crx[i] = x;
    cry[i] = y;
    crvx[i] = pvx / 4;
    crvy[i] = pvy / 4;
    crttl[i] = CRYSTAL_TTL;
    return;
  }
}

static void render_shots_and_crystals(void) {
  static const unsigned char slots[4] = {SLOT_SHOT0, SLOT_SHOT1, SLOT_SHOT2,
                                         SLOT_SHOT3};
  unsigned char i, n = 0;
  for (i = 0; i < MAX_SHOTS && n < 4; ++i)
    if (bttl[i])
      bb_spr(slots[n++], SPR_SHOT, scr_x(bx[i]) - 2, scr_y(by[i]) - 2);
  while (n < 4) bb_spr_hide(slots[n++]);

  /* the saucer's shots share a sprite, and so do the crystals */
  i = bb_frames & 1;
  if (!ettl[i]) i ^= 1;
  if (ettl[i])
    bb_spr(SLOT_ESHOT, SPR_ESHOT, scr_x(ex[i]) - 2, scr_y(ey[i]) - 2);
  else
    bb_spr_hide(SLOT_ESHOT);

  i = (unsigned char)bb_frames % MAX_CRYSTALS;
  for (n = MAX_CRYSTALS; n && !crttl[i]; --n) i = i ? i - 1 : MAX_CRYSTALS - 1;
  if (n && (crttl[i] > 75 || bb_frames & 4))
    bb_spr(SLOT_CRYSTAL, SPR_CRYSTAL, scr_x(crx[i]) - 4, scr_y(cry[i]) - 4);
  else
    bb_spr_hide(SLOT_CRYSTAL);
}

/* The saucer's shots do not come round the edges. */
static void fly_eshots(void) {
  unsigned char i;
  long nx, ny;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!ettl[i]) continue;
    --ettl[i];
    nx = (long)ex[i] + evx[i];
    ny = (long)ey[i] + evy[i];
    if (nx < 0 || nx > 65535L || ny < 0 || ny > 65535L) ettl[i] = 0;
    ex[i] = (unsigned int)nx;
    ey[i] = (unsigned int)ny;
  }
}

/* All rocks move, and as many are drawn as a frame has time for. */
static void drift_rocks(void) {
  static unsigned char i, k, high, budget;
  active_n = 0;
  for (i = 0; i < rock_cap; ++i) {
    if (!rsz[i]) continue;
    rx[i] += rvx[i];
    ry[i] += rvy[i];
    near_x[active_n] = rx[i] >> 8;
    near_y[active_n] = ry[i] >> 8;
    active_rocks[active_n++] = i;
  }
  while (rock_cap && !rsz[rock_cap - 1]) --rock_cap;
  budget = 22; /* rows of rock */
  for (k = 0; k < active_n; ++k) {
    if (draw_cur >= active_n) draw_cur = 0;
    i = active_rocks[draw_cur];
    high = rock_h[rsz[i]];
    if (budget < high) break;
    if (draw_rock(i)) budget -= high;
    ++draw_cur;
  }
}

static void drift_crystals(void) {
  unsigned char i;
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (!crttl[i]) continue;
    --crttl[i];
    crx[i] += crvx[i];
    cry[i] += crvy[i];
    if (!ship_alive ||
        !circle_hit(sx, sy, crx[i], cry[i], RAD_SHIP + RAD_CRYSTAL))
      continue;
    crttl[i] = 0;
    bb_sfx(SFX_CRYSTAL);
    award(50);
  }
}

/* The rock within `rad` of here, or NONE. */
#define NONE 255
static unsigned char rock_at(unsigned int x, unsigned int y, unsigned int rad) {
  static unsigned char i, k, hx, hy;
  hx = (x >> 8) + 20;
  hy = (y >> 8) + 20;
  for (k = 0; k < active_n; ++k) {
    if ((unsigned char)(hx - near_x[k]) > 40) continue;
    if ((unsigned char)(hy - near_y[k]) > 40) continue;
    i = active_rocks[k];
    if (rsz[i] && circle_hit(x, y, rx[i], ry[i], rock_rad[rsz[i]] + rad))
      return i;
  }
  return NONE;
}

static unsigned char shot_hits(unsigned char j) {
  unsigned char i = rock_at(bx[j], by[j], 0), sz;
  unsigned int x, y;
  int pvx, pvy;
  if (i != NONE) {
    sz = rsz[i];
    x = rx[i];
    y = ry[i];
    pvx = rvx[i] + (bvx[j] >> 5);
    pvy = rvy[i] + (bvy[j] >> 5);
    shot_down(rock_pts[sz]);
    split_rock(i, pvx, pvy);
    maybe_drop_crystal(x, y, sz, pvx, pvy);
    return 1;
  }
  if (!uon || !circle_hit(bx[j], by[j], ux, uy, saucer_rad())) return 0;
  remove_saucer();
  shot_down(ubig ? 20 : 100);
  return 1;
}

static void fly_shots(void) {
  unsigned char j;
  for (j = 0; j < MAX_SHOTS; ++j) {
    if (!bttl[j]) continue;
    bx[j] += bvx[j];
    by[j] += bvy[j];
    if (shot_hits(j)) {
      bttl[j] = 0;
    } else if (--bttl[j] == 0 && streak) {
      streak = 0;
      draw_hud();
    }
  }
}

static void update_world(void) {
  fly_eshots();
  drift_rocks();
  fly_saucer();
  drift_crystals();
  fly_shots();
  if (!rock_cap) {
    ++wave;
    start_wave();
  }
  if (beat_t && --beat_t == 0) { /* quicker the fewer rocks there are */
    bb_sfx(beat_n++ & 1 ? SFX_BEAT_A : SFX_BEAT_B);
    beat_t = 12 + (active_n > 20 ? 20 : active_n) * 2;
  }
  render_shots_and_crystals();
}

static void fire(unsigned char a) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (bttl[i]) continue;
    bttl[i] = BULLET_TTL;
    bx[i] = sx;
    by[i] = sy;
    bvx[i] = scale127(bb_cos(a), BULLET_SPEED) + svx / 13;
    bvy[i] = scale127(bb_sin(a), BULLET_SPEED) + svy / 13;
    fire_cd = FIRE_COOLDOWN;
    bb_sfx(SFX_FIRE);
    return;
  }
}

/* The ship's angle, 0 to the right. */
static unsigned char heading(void) {
  return ((sang + 128) >> 8) - 64;
}

static void steer_ship(void) {
  unsigned char a;
  unsigned int v;
  int ax, ay;
  if (bb_btn(BB_LEFT)) sang -= TURN_RATE;
  if (bb_btn(BB_RIGHT)) sang += TURN_RATE;
  a = heading();
  if (bb_btn(BB_UP)) {
    svx += scale127(bb_cos(a), THRUST_ACC);
    svy += scale127(bb_sin(a), THRUST_ACC);
  }
  if (svx) svx = apply_drag(svx);
  if (svy) svy = apply_drag(svy);
  if (bb_abs(svx) >= 1850 || bb_abs(svy) >= 1850) { /* too fast? */
    ax = svx >> 4;
    ay = svy >> 4;
    v = bb_isqrt((unsigned long)ax * ax + (unsigned long)ay * ay);
    if (v > 163) {
      svx = (int)((long)svx * 164 / v);
      svy = (int)((long)svy * 164 / v);
    }
  }
  sx += (svx + 2) >> 2;
  sy += (svy + 2) >> 2;
  if (fire_cd) --fire_cd;
  if (bb_btn(BB_FIRE) && !fire_cd) fire(a);
  if (bb_btnp(BB_DOWN)) hyperspace();
  if (invuln) --invuln;
}

/* What the ship runs into is gone with it. */
static unsigned char ship_hit(void) {
  unsigned char i;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!ettl[i] || !circle_hit(sx, sy, ex[i], ey[i], RAD_SHIP)) continue;
    ettl[i] = 0;
    return 1;
  }
  i = rock_at(sx, sy, RAD_SHIP);
  if (i != NONE) {
    split_rock(i, rvx[i], rvy[i]);
    return 1;
  }
  if (!uon || !circle_hit(sx, sy, ux, uy, saucer_rad() + RAD_SHIP)) return 0;
  remove_saucer();
  return 1;
}

static void update_play(void) {
  steer_ship();
  update_world();
  if (ship_alive && !invuln && ship_hit()) kill_ship();
  if (!ship_alive) return;
  if (invuln && !(bb_frames & 2)) {
    bb_spr_hide(SLOT_SHIP);
    return;
  }
  bb_spr(SLOT_SHIP, SPR_SHIP_0 + ((unsigned char)(heading() + 8) >> 4),
         scr_x(sx) - 12, scr_y(sy) - 10);
  bb_spr_color(SLOT_SHIP,
               bb_btn(BB_UP) && bb_frames & 2 ? BB_YELLOW : BB_WHITE);
}

static void update_dead(void) {
  update_world();
  if (respawn_t)
    --respawn_t;
  else if (clear_at(32768u, 32768u, SAFE_RAD - 3855))
    respawn_ship();
}

static void update_over(void) {
  if (over_t)
    --over_t;
  else if (bb_btnp(BB_FIRE))
    start_game();
}

static void init_title(void) {
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_room(ROOM_TITLE);
  bb_music(SONG_SPACE);
  if (best) {
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_score(19, 20, best, 1, BB_WHITE);
  }
}

static void update_title(void) {
  bb_text(14, 22, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
  bb_spr(SLOT_SHIP, SPR_SHIP_0 + ((bb_frames >> 2) & 15), 148, 84);
  if (bb_btnp(BB_FIRE)) start_game();
}

int main(void) {
  bb_init();
  make_rocks();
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
