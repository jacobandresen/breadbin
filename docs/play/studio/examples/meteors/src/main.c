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
#include "bbpop.h"
#include "bbgame.h"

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
#define ESHOT_SPEED   501 /* pos-units/frame (~0.382 field/s) */
#define BULLET_TTL    42  /* 0.84 s at 50 fps */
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

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned int turn_rate = 751; /* 65536ths of a turn a frame */
unsigned char thrust = 40;    /* quarter-pos-units/frame^2 */
int bullet_speed = 887;       /* pos-units/frame (~0.677 field/s) */
unsigned char fire_wait = 11; /* frames from shot to shot */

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
/* Caught since one last faded: each pays 500 more, up to four times, and the
 * colour of all of them shows it. */
static unsigned char crystal_run;
static const unsigned char crystal_ink[4] = {BB_CYAN, BB_LIGHTGREEN, BB_PINK,
                                             BB_YELLOW};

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

/* How keen the saucers of a wave are, 0 to 6: the CHILL ones are as two waves before, the WICKED ones as three on. */
static unsigned char saucer_level(unsigned char w) {
  w = bb_by_ai(w > 2 ? w - 2 : 1, w, w + 3);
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
  unsigned char m;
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
    bb_bhearts(35, lives);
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

/* A few words over the middle, flipped in and flipped out again, so that the sky is whole after them */
static char banner[11];
static unsigned char banner_t;

static void flip_banner(unsigned char ink) {
  unsigned char i;
  for (i = 0; banner[i]; ++i)
    if (banner[i] != ' ') bb_ink(15 + i, 8, 1, 1, ink, BB_BLACK);
  bb_btext(15, 8, banner);
}

static void announce(const char *s) {
  unsigned char i;
  if (banner_t) flip_banner(BB_BLUE);
  strcpy(banner, s);
  if (s[0] == ' ') { /* the wave's number */
    i = 7;
    if (wave > 9) banner[i++] = '0' + wave / 10;
    banner[i] = '0' + wave % 10;
  }
  flip_banner(BB_YELLOW);
  banner_t = 100;
}

static void award(unsigned int tens) {
  score += tens;
  while (score >= next_extra) {
    if (lives < 99) ++lives;
    next_extra += 1000;
    bb_sfx(SFX_CRYSTAL);
    announce("EXTRA LIFE");
  }
  draw_hud();
}

/* The player shot something. */
static void shot_down(unsigned char tens, unsigned int x, unsigned int y) {
  unsigned char times = streak_mult();
  unsigned int pts = tens * times;
  if (times > 1)
    bb_pop(SPR_POINTS, scr_x(x), scr_y(y), pts * 10, times, BB_YELLOW);
  if (streak < 200) ++streak;
  bb_sfx(SFX_BOOM);
  award(pts);
}

/* The rocks are pictures in TILES, as in Blip: angular chips with a dotted rim and round craters. As big as they are
 * hit: a radius on this field, wider than it is high, is an ellipse. Two large ones, 40 x 22 pixels in 5 by 3 tiles, a
 * middling one of 20 x 12 and a small one of 10 x 7. From wave 3 on, more and more rocks are flowers instead, of the
 * same sizes. */

/* A rock moves by 2 pixels, a byte is 8: so each is kept 4 times, a byte wider, moved 0, 2, 4 and 6 to the right. */
#define LG_SIZE (6 * 22)
#define MD_SIZE (4 * 12)
#define SM_SIZE (3 * 7)
static unsigned char moved_lg[3][4][LG_SIZE], moved_md[2][4][MD_SIZE],
  moved_sm[2][4][SM_SIZE]; /* the last of each: the flower */
static const unsigned char rock_wb[4] = {3, 3, 4, 6};
static const unsigned char rock_h[4] = {7, 7, 12, 22};
static const unsigned char rock_hw[4] = {5, 5, 10, 20};
/* A rock's colour is the purple of wave 1 or some places from it round the rainbow: further every wave, and from wave 4
 * on all of them drift round it, as in Blip. */
static unsigned char rock_ink(unsigned char i) {
  static const unsigned char rainbow[8] = {BB_PURPLE,    BB_PINK,     BB_ORANGE,
                                           BB_YELLOW,    BB_GREEN,    BB_CYAN,
                                           BB_LIGHTBLUE, BB_LIGHTBLUE};
  static const unsigned char places[4][4] = {
    {0, 0, 0, 0}, {0, 7, 0, 1}, {0, 6, 1, 5}, {0, 5, 2, 7}};
  unsigned char at = places[wave < 4 ? wave - 1 : 3][i & 3];
  if (wave > 3) at += (unsigned char)(bb_frames >> 7);
  return rainbow[at & 7];
}

/* A quarter of the rocks on wave 3, half on 4, then three quarters, and nearly all */
static unsigned char is_flower(unsigned char i) {
  static const unsigned char turn[8] = {3, 6, 1, 5, 0, 7, 2, 4};
  if (wave < 3) return 0;
  return turn[i & 7] < (wave > 5 ? 7 : (wave - 2) * 2);
}

static void move_rock(unsigned char tile, unsigned char *to, unsigned char wb,
                      unsigned char h) {
  unsigned char k, x, y, b, carry;
  const unsigned char *last = to;
  for (y = 0; y < h; ++y) {
    for (x = 0; x < wb - 1; ++x)
      *to++ = bb_tile_picture(tile + (y >> 3) * 16 + x)[y & 7];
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
  move_rock(TILE_ROCK, moved_lg[0][0], 6, 22);
  move_rock(TILE_ROCK_2, moved_lg[1][0], 6, 22);
  move_rock(TILE_FLOWER, moved_lg[2][0], 6, 22);
  move_rock(TILE_MID_ROCK, moved_md[0][0], 4, 12);
  move_rock(TILE_MID_FLOWER, moved_md[1][0], 4, 12);
  move_rock(TILE_SMALL_ROCK, moved_sm[0][0], 3, 7);
  move_rock(TILE_SMALL_FLOWER, moved_sm[1][0], 3, 7);
}

/* Give the cells of rock i a colour. Leaving them (BB_BLUE, the sky's), the
 * level on the bottom line gets its grey back. */
static void ink_rock(unsigned char i, unsigned char ink) {
  unsigned char cx = rdx[i] >> 2, cy = rdy[i] >> 3, w = rock_wb[rsz[i]],
                end = ((unsigned char)(rdy[i] + rock_h[rsz[i]] - 1) >> 3) + 1;
  if (cx + w > 40) w = 40 - cx;
  bb_ink(cx, cy, w, end - cy, ink, BB_BLACK);
  if (end == 25 && ink == BB_BLUE && cx < 12)
    bb_ink(cx, 24, cx + w > 12 ? 12 - cx : w, 1, BB_LIGHTGREY, BB_BLACK);
}

/* Flip rock i in or out. */
static void blit_rock(unsigned char i) {
  unsigned char sz = rsz[i], k = rdx[i] & 3, flower = is_flower(i);
  bb_blit((int)(rdx[i] >> 2) << 3, rdy[i],
          sz == 3   ? moved_lg[flower ? 2 : i & 1][k]
          : sz == 2 ? moved_md[flower][k]
                    : moved_sm[flower][k],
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
      ink_rock(j, rock_ink(j));
}

static unsigned char draw_rock(unsigned char i) {
  unsigned char sz = rsz[i], col, py, stays;
  int px, y;
  px = bb_clamp(scr_x(rx[i]) - rock_hw[sz], 0, 320 - 2 * rock_hw[sz]);
  y = bb_clamp(scr_y(ry[i]) - (rock_h[sz] >> 1), 10, 199 - rock_h[sz]);
  col = px >> 1;
  py = y & 0xfe;
  if (rvis[i] && col == rdx[i] && py == rdy[i]) return 0;
  /* does it stay in its cells? their colour is right then */
  stays = rvis[i] && !((rdx[i] ^ col) & 0xfc) && !((rdy[i] ^ py) & 0xf8) &&
          !((unsigned char)((rdy[i] + rock_h[sz] - 1) ^ (py + rock_h[sz] - 1)) &
            0xf8);
  if (stays)
    blit_rock(i);
  else
    erase_rock(i);
  rdx[i] = col;
  rdy[i] = py;
  blit_rock(i);
  if (stays) return 1;
  ink_rock(i, rock_ink(i));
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

/* A faint round cloud about column cx, line y: in dots, for lines would cut up the rocks that cross it. */
static void nebula(unsigned char cx, unsigned char y, unsigned char lines) {
  static const unsigned char half[12] = {9, 9, 9, 9, 8, 8, 8, 7, 6, 5, 4, 2};
  static unsigned char dots[18];
  unsigned char k, w;
  for (k = 0; k < lines; ++k) {
    memset(dots, k & 1 ? 0x22 : 0x88, 18);
    w = half[k + 12 - lines];
    bb_blit((cx - w) << 3, y - 4 * k, dots, w << 1, 1);
    bb_blit((cx - w) << 3, y + 4 * k, dots, w << 1, 1);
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
  nebula(10, 70, 12);
  nebula(30, 142, 9);
  for (i = 0; i < 42; ++i)
    bb_plot((i * 53 + 17) % 316, 14 + (i * 37 + 11) % 176);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_pen(BB_COPY);
  bb_blit(8, 0, bb_tile_picture(TILE_COIN), 1, 8);
  memset(hud_score, 32, sizeof hud_score);
  hud_mult = 1;
  hud_lives = 0;
  draw_hud();
}

/* A mushroom behind the field, w wide each way from the middle of its cap. */
static void mushroom(int x, int y, unsigned char w) {
  unsigned char a, tall = w - (w >> 3);
  int x0 = x + w, y0 = y, x1, y1;
  for (a = 16; a; a += 16) { /* the cap, and its flat underside */
    x1 = x + scale127(bb_cos(a), w);
    y1 = y + scale127(bb_sin(a), a > 128 ? tall : w >> 2);
    bb_line(x0, y0, x1, y1);
    x0 = x1;
    y0 = y1;
  }
  bb_line(x0, y0, x + w, y);
  x1 = w >> 2;
  y1 = y + w + 4;
  bb_line(x - x1, y + x1 + 2, x - x1 - 2, y1);
  bb_line(x + x1, y + x1 + 2, x + x1 + 2, y1);
  bb_line(x - x1 - 1, y1 + 1, x + x1 + 1, y1 + 1);
  bb_circle(x - (w >> 1), y - (w >> 1), w >> 3);
  bb_circle(x + (w >> 3), y - tall + (w >> 2) + 2, w >> 3);
  bb_circle(x + (w >> 1) + 2, y - (w >> 2) - 2, w >> 4);
}

/* The field turns strange with the waves: mushrooms at the hearts of the
 * clouds from the third on, then a thread from one to the other, then more. */
static void sprout(void) {
  unsigned char i;
  if (wave == 3) {
    mushroom(84, 62, 26);
    mushroom(236, 126, 30);
  } else if (wave == 4) {
    for (i = 0; i < 64; ++i) bb_plot(90 + i * 2, 94 + i + (bb_sin(i * 4) >> 3));
  } else if (wave == 6) {
    mushroom(250, 46, 16);
    mushroom(48, 150, 20);
  } else if (wave == 8) {
    mushroom(160, 40, 14);
    mushroom(136, 160, 18);
  }
}

static void start_wave(void) {
  unsigned char i, n = wave > 12 ? 14 : 2 + wave, dir;
  unsigned int x, y, speed;
  for (i = 0; i < MAX_ROCKS; ++i) {
    erase_rock(i);
    rsz[i] = 0;
  }
  rock_cap = 0;
  sprout();
  bb_music(wave < 3 ? SONG_DRIFT : wave < 5 ? SONG_BLOOM : SONG_STORM);
  draw_level();
  announce("  WAVE    ");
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
  streak = crystal_run = uon = 0;
  memset(bttl, 0, sizeof bttl);
  memset(ettl, 0, sizeof ettl);
  memset(crttl, 0, sizeof crttl);
  memset(rvis, 0, sizeof rvis);
  bb_spr_all_hide();
  saucer_cd = bb_rnd_range(saucer_spawn_min(1), saucer_spawn_max(1));
  banner_t = 0;
  setup_bitmap();
  respawn_ship();
  start_wave();
}

static void kill_ship(void) {
  if (!ship_alive) return;
  ship_alive = streak = crystal_run = 0;
  bb_spr_hide(SLOT_SHIP);
  bb_sfx(SFX_BOOM);
  --lives;
  draw_hud();
  if (lives) {
    state = STATE_DEAD;
    respawn_t = RESPAWN_DELAY;
    return;
  }
  state = STATE_OVER;
  over_t = OVER_DELAY;
  /* a plate, for the words to be read on */
  bb_pen(BB_ERASE);
  bb_fill(104, 80, 112, 48);
  bb_pen(BB_COPY);
  bb_ink(13, 10, 14, 2, BB_RED, BB_BLACK);
  bb_ink(13, 12, 14, 2, BB_YELLOW, BB_BLACK);
  bb_ink(13, 14, 14, 2, BB_WHITE, BB_BLACK);
  bb_btext(15, 11, "GAME  OVER");
  bb_btext(14, 14, "PRESS  FIRE");
  if (best) {
    bb_btext(15, 12, score > best ? "NEW BEST!" : "BEST");
    if (score <= best) bb_bscore(20, 12, best * 10L, 6);
  }
  if (score > best) best = score;
  bb_pen(BB_FLIP);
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
  unsigned char i, a, off = ubig ? bb_by_ai(24, 13, 6) : 1;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (ettl[i]) continue;
    a = bb_atan2((int)(((long)sy - uy) >> 2), (int)(((long)sx - ux) >> 2));
    a += bb_rnd() % (2 * off + 1) - off;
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
}

/* Does a saucer's shot come by here within half a second? */
static unsigned char in_fire(unsigned int x, unsigned int y) {
  unsigned char i, k;
  for (i = 0; i < MAX_ESHOTS; ++i)
    for (k = 0; ettl[i] && k < 32; k += 8)
      if (circle_hit(x, y, ex[i] + evx[i] * k, ey[i] + evy[i] * k, 3000))
        return 1;
  return 0;
}

/* To a place with nothing near, if one is found; one jump in twenty kills. */
static void hyperspace(void) {
  unsigned char tries = 16;
  bb_sfx(SFX_WARP);
  do {
    sx = bb_rnd16();
    sy = bb_rnd16();
  } while (--tries &&
           (!clear_at(sx, sy, 5200) || in_fire(sx, sy) ||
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

static void draw_flying(void) {
  static const unsigned char slots[4] = {SLOT_SHOT0, SLOT_SHOT1, SLOT_SHOT2,
                                         SLOT_SHOT3};
  unsigned char i, n = 0;
  if (uon) {
    bb_spr(SLOT_SAUCER, SPR_SAUCER, scr_x(ux) - 10, scr_y(uy) - 6);
    bb_spr_color(SLOT_SAUCER, ufire_t < 16 && bb_frames & 2 ? BB_WHITE
                              : ubig                        ? BB_ORANGE
                                                            : BB_PINK);
  }
  for (i = 0; i < MAX_SHOTS && n < 4; ++i)
    if (bttl[i])
      bb_spr(slots[n++], SPR_SHOT, scr_x(bx[i]) - 2, scr_y(by[i]) - 2);
  i = n < 4 && bb_pop_show(SLOT_SHOT3, SPR_POINTS) ? 3 : 4;
  while (n < i) bb_spr_hide(slots[n++]);

  /* the saucer's shots share a sprite, and so do the crystals */
  i = bb_frames & 1;
  if (!ettl[i]) i ^= 1;
  if (ettl[i])
    bb_spr(SLOT_ESHOT, SPR_ESHOT, scr_x(ex[i]) - 2, scr_y(ey[i]) - 2);
  else
    bb_spr_hide(SLOT_ESHOT);

  i = (unsigned char)bb_frames % MAX_CRYSTALS;
  for (n = MAX_CRYSTALS; n && !crttl[i]; --n) i = i ? i - 1 : MAX_CRYSTALS - 1;
  if (n && (crttl[i] > 75 || bb_frames & 4)) {
    bb_spr(SLOT_CRYSTAL, SPR_CRYSTAL, scr_x(crx[i]) - 4, scr_y(cry[i]) - 4);
    bb_spr_color(SLOT_CRYSTAL, crystal_ink[crystal_run]);
  } else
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

/* All rocks move on by this many frames. */
static void drift_rocks(unsigned char frames) {
  static unsigned char i, k;
  static int dx, dy;
  active_n = 0;
  for (i = 0; i < rock_cap; ++i) {
    if (!rsz[i]) continue;
    dx = rvx[i];
    dy = rvy[i];
    for (k = frames; k; --k) {
      rx[i] += dx;
      ry[i] += dy;
    }
    near_x[active_n] = rx[i] >> 8;
    near_y[active_n] = ry[i] >> 8;
    active_rocks[active_n++] = i;
  }
  while (rock_cap && !rsz[rock_cap - 1]) --rock_cap;
}

/* As many as there is time for. */
static void draw_rocks(void) {
  static unsigned char i, k, high, budget;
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

static void drift_crystals(unsigned char frames) {
  unsigned char i, k;
  for (i = 0; i < MAX_CRYSTALS; ++i) {
    if (!crttl[i]) continue;
    for (k = frames; k && crttl[i]; --k) {
      --crttl[i];
      crx[i] += crvx[i];
      cry[i] += crvy[i];
    }
    if (!crttl[i]) crystal_run = 0;
    if (!crttl[i] || !ship_alive ||
        !circle_hit(sx, sy, crx[i], cry[i], RAD_SHIP + RAD_CRYSTAL))
      continue;
    crttl[i] = 0;
    bb_sfx(SFX_CRYSTAL);
    k = crystal_run + 1;
    bb_pop(SPR_POINTS, scr_x(sx), scr_y(sy), 500 * k, 1,
           crystal_ink[crystal_run]);
    award(50 * k);
    if (k < 4) crystal_run = k;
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
    shot_down(rock_pts[sz], x, y);
    split_rock(i, pvx, pvy);
    maybe_drop_crystal(x, y, sz, pvx, pvy);
    return 1;
  }
  if (!uon || !circle_hit(bx[j], by[j], ux, uy, saucer_rad())) return 0;
  remove_saucer();
  shot_down(ubig ? 20 : 100, ux, uy);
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

/* What flies fast goes a frame at a time. */
static void fly_all(void) {
  fly_eshots();
  fly_saucer();
  fly_shots();
  if (beat_t && --beat_t == 0) { /* quicker the fewer rocks there are */
    bb_sfx(beat_n++ & 1 ? SFX_BEAT_A : SFX_BEAT_B);
    beat_t = 12 + (active_n > 20 ? 20 : active_n) * 2;
  }
}

/* The rest once for all the frames that passed. */
static void drift_all(unsigned char frames) {
  drift_rocks(frames);
  drift_crystals(frames);
  if (!rock_cap) {
    ++wave;
    start_wave();
  }
  draw_rocks();
  draw_flying();
}

static void fire(unsigned char a) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (bttl[i]) continue;
    bttl[i] = BULLET_TTL;
    bx[i] = sx;
    by[i] = sy;
    bvx[i] = scale127(bb_cos(a), bullet_speed) + svx / 13;
    bvy[i] = scale127(bb_sin(a), bullet_speed) + svy / 13;
    fire_cd = fire_wait;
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
  if (bb_btn(BB_LEFT)) sang -= turn_rate;
  if (bb_btn(BB_RIGHT)) sang += turn_rate;
  a = heading();
  if (bb_btn(BB_UP)) {
    svx += scale127(bb_cos(a), thrust);
    svy += scale127(bb_sin(a), thrust);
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
  unsigned char frames = 0;
  do {
    ++frames;
    steer_ship();
    fly_all();
  } while (state == STATE_PLAY && bb_again());
  drift_all(frames);
  if (banner_t > frames) {
    banner_t -= frames;
  } else if (banner_t) {
    banner_t = 0;
    flip_banner(BB_BLUE);
  }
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
  unsigned char frames = 0;
  do {
    ++frames;
    fly_all();
    if (respawn_t) --respawn_t;
  } while (bb_again());
  drift_all(frames);
  if (!respawn_t && clear_at(32768u, 32768u, SAFE_RAD - 3855)) respawn_ship();
}

static void init_title(void);

static void update_over(void) {
  if (over_t)
    --over_t;
  else if (bb_btnp(BB_FIRE))
    start_game();
  else if (bb_btnp(BB_LEFT | BB_RIGHT)) /* another level of AI */
    init_title();
}

static void init_title(void) {
  state = STATE_TITLE;
  bb_spr_all_hide();
  bb_splits_clear();
  bb_textmode();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_room(ROOM_TITLE);
  bb_music(SONG_DRIFT);
  bb_show_best(14, 20, best);
}

static void update_title(void) {
  bb_ai_choice(23);
  bb_press_fire(22, BB_WHITE);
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
