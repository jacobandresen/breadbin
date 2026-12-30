/* Orbit - fly the rim of a star tunnel firing inward (1P or 2P co-op).
 * Implements blip-spec/orbit.spec on C64 with breadbin runtime.
 *
 *   stick       fly to that place on the rim (8-way; hold at ship to orbit)
 *   fire        shoot inward (hold >1s when charged, or up+down, for cannon)
 *   2P co-op:   port 2 = Ship 1, port 1 = Ship 2 (press P2 fire to join)
 */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbgame.h"

#define CX          160
#define CY          104
#define RIM_R       76

#define SLOT_P1     0
#define SLOT_P2     1
#define SLOT_SHOT   2
#define SLOT_FOE    3

#define MAX_SHOTS   4
#define MAX_CANNONS 2
#define MAX_FOES    32
#define MAX_BOLTS   8
#define MAX_HAZ     4
#define STARS       8

#define STAR_FALL   135 /* frames to the rim, */
#define STAR_GONE   265 /* and until it goes */

#define CANNON_MAX  240
#define CANNON_MIN  80
#define GATE_HALF   4806u  /* ~0.88 hours in 0..65535 */
#define LANE_GAP    13200u /* >= 2.4 hours in 0..65535 */

enum {
  ST_TITLE,
  ST_PLAY,
  ST_WAVE_CLEAR,
  ST_STOP_INTRO,
  ST_BONUS,
  ST_FRIEND,
  ST_CONTINUE,
  ST_GAMEOVER,
  ST_HOME,
  ST_BRIEF /* the card before a stop */
};
enum { F_OFF, F_QUEUE, F_ENTER, F_JOIN, F_SETTLED, F_GLOW, F_DIVE, F_LEAVE };
enum { H_OFF, H_ROCK, H_GATE };
enum { HS_WARN, HS_MOVE };
enum { PAT_S, PAT_L, PAT_E, PAT_D }; /* spiral, loop, eight, edge */

/* f_flags */
#define FF_BACK    1 /* flies its pattern the other way round */
#define FF_FIRED   2
#define FF_SHOOTER 4 /* the one of its swirl that shoots on the way in */

/* The stops are the rooms "stop 1" to "stop 8". Painted in each are its three
 * waves, a row each, and in it the ways its four swirls come in (from the third
 * tile on, every other one). Its values: its name, its planet's colour, what the
 * card before it says and what the friend asks; when the first swirl comes, the
 * one after it and the third, and the least time from rock to rock and gate to
 * gate (none: there are none), all in 1/50 s; mirror, narrow and dust are 1 where
 * swirls have a twin, the ring draws in and dust hides the foes. The friend's
 * wish is 1: this many (wish count) whole swirls, 2: no more rocks hit than
 * this, 3: gates, 4: no ship lost, 5: full cannons; and the gift is 1: a shield,
 * 2: double shot, 3: a full cannon, 4: a slower wave. */
#define STOP_NOW (ROOM_STOP_1 + stop_idx(wave))
static void read_stop(unsigned char s) {
  bb_room_get(ROOM_STOP_1 + s, BB_SPARE_2);
}

/* The way in of swirl n (0 to 3) of a wave (0 to 2) of the stop last read */
static unsigned char way_in(unsigned char w, unsigned char n) {
  unsigned char way = BB_SPARE_2[(w + 1) * 40 + 2 + n * 2] - TILE_MAP_SPIRAL;
  return way > PAT_D ? PAT_S : way; /* something else painted there */
}

/* The ways of the foes, 33 places along each: the turn, 256 to the ring, and how far out, 128 at the rim. The four ways
 * in, and then the dive: how much of its turn and of its way out is done, 255 for all. */
#define DIVE 4
static const unsigned char way_knots[5][2][33] = {
  {{0,   10,  19,  29,  38,  48,  58,  67,  77,  86,  96,
    106, 115, 125, 134, 144, 154, 163, 173, 182, 192, 202,
    211, 221, 230, 240, 250, 3,   13,  22,  32,  42,  51},
   {8,  21, 31, 40, 48, 56, 63, 69, 75, 80, 85, 88, 92, 94, 96, 98, 99,
    99, 98, 97, 95, 92, 89, 86, 81, 76, 71, 65, 58, 51, 43, 33, 20}},
  {{0,  0,  0,  0,  0,  0, 0, 0, 0, 0, 0, 2, 6, 10, 15, 20, 24,
    28, 31, 31, 27, 18, 8, 2, 0, 0, 0, 0, 0, 0, 0,  0,  0},
   {6,  8,  13, 20, 28, 37, 46, 54, 60, 63, 68, 79, 87, 93, 95, 93, 88,
    80, 70, 59, 49, 44, 45, 53, 64, 62, 57, 50, 42, 34, 27, 22, 20}},
  {{0,   10,  19,  28,  36,  42,  47,  50,  51,  50,  47,
    42,  36,  28,  19,  10,  0,   246, 237, 228, 220, 214,
    209, 206, 205, 206, 209, 214, 220, 228, 237, 246, 0},
   {18, 27, 34, 41, 48, 54, 60, 66, 70, 75, 79, 82, 85, 87, 88, 89, 90,
    89, 88, 87, 85, 82, 79, 75, 70, 66, 60, 54, 48, 41, 34, 27, 18}},
  {{0,   8,   15,  23,  30,  38,  46,  53,  61,  68,  76,
    84,  91,  99,  106, 114, 122, 129, 137, 144, 152, 160,
    167, 175, 182, 190, 198, 205, 213, 220, 228, 236, 243},
   {169, 164, 157, 150, 143, 135, 127, 120, 112, 105, 98,
    91,  84,  77,  70,  64,  58,  53,  48,  43,  38,  34,
    31,  28,  25,  23,  22,  21,  20,  20,  20,  20,  20}},
  {{0,   1,   4,   9,   15,  24,  33,  43,  55,  68,  81,
    94,  108, 123, 137, 151, 165, 179, 192, 204, 215, 225,
    234, 242, 248, 252, 255, 255, 255, 255, 255, 255, 255},
   {0,   1,   3,   6,   9,   13,  18,  22,  28,  34,  40,
    46,  53,  60,  68,  76,  84,  93,  102, 111, 120, 130,
    140, 150, 161, 172, 183, 194, 206, 218, 230, 242, 255}}};
/* every place */
static unsigned char way_out[5][256], last_turn[256];
static unsigned char *const way_turn[5] = {
  BB_SPARE, BB_SPARE + 256, BB_SPARE + 512, BB_SPARE + 768, last_turn};

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
int ship_speed = 668;        /* 65536ths of the rim a frame */
unsigned char fire_wait = 6; /* frames from shot to shot */

/* Core game state */
static unsigned char gstate, in_bmp, two_player;
static unsigned char wave, lives, dbl_shot, shield;
static unsigned char swirl_streak, slow_wave, slow_active, used_continue;
static unsigned char cur_rim_r, rim_phase;
static unsigned long score, best, record, next_extra;
static unsigned int dead_t, invuln_t, state_t;

/* Per-stop call counters */
static unsigned char whole_swirls_got, rock_hits, gates_opened;
static unsigned char ships_lost_stop, full_cannons_fired;

/* Players */
static unsigned short p_ang[2];
static int p_vel[2];
static unsigned char p_last_dir[2], p_orbit[2], p_fire_cd[2], p_fire_hold[2];
static unsigned char p_cannon[2];

/* Shots */
static unsigned char sh_on[MAX_SHOTS];
static unsigned int sh_ang[MAX_SHOTS];
static int sh_r[MAX_SHOTS];

/* Cannon waves */
static unsigned char cn_on[MAX_CANNONS];
static unsigned int cn_ang[MAX_CANNONS], cn_sweep[MAX_CANNONS];
static int cn_r[MAX_CANNONS];

/* Foes */
static unsigned char f_st[MAX_FOES], f_swirl[MAX_FOES], f_pat[MAX_FOES],
  f_flags[MAX_FOES];
static unsigned char foe_cap; /* no foe from here on */
static unsigned short f_t[MAX_FOES], f_ang[MAX_FOES], f_home[MAX_FOES];
static int f_r[MAX_FOES];
/* the angle and depth its way starts from, and how far a dive turns */
static unsigned short f_from[MAX_FOES];
static unsigned char f_deep[MAX_FOES];
static signed char f_turn[MAX_FOES];
static unsigned short gather_ang; /* the ring they gather in goes round */
static unsigned char gather_t;

/* Swirls */
static unsigned char sw_alive[4], sw_settled[4], sw_spawned;
static unsigned int sw_timer;

/* Bolts */
static unsigned char b_on[MAX_BOLTS];
static unsigned int b_ang[MAX_BOLTS];
static int b_r[MAX_BOLTS];

/* Rocks & Gates */
static unsigned char h_kind[MAX_HAZ], h_st[MAX_HAZ], h_posts[MAX_HAZ];
static unsigned int h_t[MAX_HAZ], h_ang[MAX_HAZ];
static int h_r[MAX_HAZ];
static unsigned int rock_t, gate_t;

/* Buoys */
static unsigned char by_on[3], by_phase, by_wait, by_next, by_turn;
static unsigned int by_ang[3], by_timer, by_mid;
static int by_r[3];

/* Dive & Retreat timers */
static unsigned int dive_t, retreat_t;

/* The shooting star that every third whole swirl in a row brings: frames since it left the middle (0: none), and where to */
static unsigned int star_t, star_ang;
static int star_r;

/* Bonus flight */
static unsigned char bn_flight, bn_cleared, bn_kills;

/* Stars & HUD dirty flag */
static unsigned char st_ang[STARS], st_rad[STARS], hud_dirty;
static int st_x[STARS], st_y[STARS];
static unsigned long hud_last_score;
static unsigned char hud_last_lives, hud_last_run, hud_last_can, hud_last_wave,
  hud_last_call;

/* Two explosions: how long yet, and where on the screen */
#define BOOMS     2
#define BOOM_LONG 18
static unsigned char boom_t[BOOMS], boom_next;
static int boom_x[BOOMS], boom_y[BOOMS];

/* Tracked BB_FLIP line for cannon flash */
static unsigned char fl_on;
static int fl_x0, fl_y0;

/* ---- math helpers ---- */

static unsigned int ang_dist(unsigned int a, unsigned int b) {
  unsigned short d = a - b;
  return d > 32768u ? (unsigned short)-d : d;
}

static unsigned char stop_idx(unsigned char w) {
  static unsigned char at, of; /* it is asked for all the time, and divides */
  if (w != at) {
    at = w;
    of = (unsigned char)(w - 1) / 3;
  }
  return of;
}

static unsigned int wave_pace(unsigned char w) {
  unsigned int p = 920 + ((w - 1) * 420 + 11) / 23;
  return slow_active ? (p * 3 + 2) / 4 : p;
}

static unsigned int wave_dive_frames(unsigned char w) {
  unsigned char t = 125 - ((w - 1) * 55 + 11) / 23;
  return t + bb_by_ai(t / 3, 0, -(t >> 2));
}

static unsigned char wave_max_divers(unsigned char w) {
  return 1 + w / 12;
}

static unsigned char wave_max_bolts(unsigned char w) {
  return 2 + w * 5 / 24;
}

/* This wave's speeds, worked out once (32-bit divisions are slow). */
static unsigned int dive_step, entry_step;
/* What comes up the tunnel is quicker the further out it is: twice its step at
 * each 32nd of its depth. Bolts and gates, and the rocks, a bit quicker. */
static unsigned char rush[2][45];
static unsigned char cached_wave, cached_slow;

static void refresh_wave_cache(void) {
  unsigned int p;
  unsigned long at;
  unsigned char i;
  if (wave == cached_wave && slow_active == cached_slow) return;
  cached_wave = wave;
  cached_slow = slow_active;
  p = wave_pace(wave);
  dive_step = p + p / 20; /* 65536 are all of a way */
  entry_step = p * 2ul / 3;
  if (p > 1150) p = 1150;
  for (i = 0, at = 241ul * p + 20000; i < 45; ++i, at += 32ul * p) {
    rush[0][i] = (unsigned int)(at >> 8) / 157;
    rush[1][i] = (unsigned int)(at >> 8) / 135;
  }
}

/* The way out from r, this frame. */
static unsigned char turn; /* it is the shots' frame, or the foes' */
#define RUSH(kind, r) ((unsigned char)(rush[kind][(r) >> 5] + turn) >> 1)

static void make_ways(void) {
  unsigned char w, i, k, a, d;
  int x, y, dx, dy;
  for (w = 0; w < 5; ++w) {
    for (i = 0; i < 32; ++i) {
      a = way_knots[w][0][i];
      d = way_knots[w][1][i];
      dx = (signed char)(way_knots[w][0][i + 1] - a) * 32;
      dy = (way_knots[w][1][i + 1] - d) * 32;
      x = y = 128;
      for (k = i << 3; k < (unsigned char)(i << 3) + 8; ++k) {
        way_turn[w][k] = a + (x >> 8);
        way_out[w][k] = d + (y >> 8);
        x += dx;
        y += dy;
        if (k == 255) break;
      }
    }
  }
}

static unsigned char current_run(void) {
  return bb_clamp(swirl_streak, 1, 4);
}

static unsigned char rad_px(int r) {
  if (r <= 0) return 0;
  if (r > 1080) r = 1080;
  return ((unsigned int)r >> 2) * cur_rim_r >> 8;
}

static int rx_of(unsigned char a, unsigned char r) {
  return CX + bb_cosr(a, r);
}

static int ry_of(unsigned char a, unsigned char r) {
  return CY + bb_sinr(a, r);
}

/* Something worth a word: it stands in the top row for a second and a half. */
static const char *said;
static unsigned char said_t;

static void call_out(const char *s) {
  said = s;
  said_t = 30; /* pictures */
  hud_dirty = 1;
}

static void add_score(unsigned int pts) {
  score += pts;
  while (score >= next_extra) {
    call_out(" EXTRA SHIP ");
    ++lives;
    next_extra += 50000UL;
  }
  hud_dirty = 1;
}

/* Something is shot to pieces at `ang`, `depth` out: its points rise from there. */
static void blast(unsigned int pts, unsigned int ang, int depth) {
  unsigned char a = ang >> 8, r = rad_px(depth);
  add_score(pts);
  bb_pop(SPR_POINTS, rx_of(a, r), ry_of(a, r), pts, 1,
         pts < 500 ? BB_WHITE : BB_YELLOW);
  bb_sfx(SFX_BOOM);
}

/* ---- hud & bitmap ---- */

/* What the friend asks of this stop: how many, and how many so far. Of rocks and ships, that is how many are still to
 * spare. */
static unsigned char call_goal, call_count;
static void count_call(void) {
  unsigned char kind = room_wish[STOP_NOW], n;
  call_goal = room_wish_count[STOP_NOW] + (kind == 2 || kind == 4);
  n = kind == 1   ? whole_swirls_got
      : kind == 2 ? call_goal - rock_hits
      : kind == 3 ? gates_opened
      : kind == 4 ? !ships_lost_stop
                  : full_cannons_fired;
  if (n > call_goal) n = kind == 2 ? 0 : call_goal; /* (below 0 it wraps) */
  call_count = n;
}

/* Does it go as the friend asks? */
static unsigned char pleased(void) {
  count_call();
  return room_wish[STOP_NOW] == 2 ? call_count : call_count == call_goal;
}

static unsigned char light_hours(void) {
  return wave < 25 ? 104 - wave * 4 : 0;
}

/* They are written from cell cx on: up to 100, close to what follows. */
static void show_hours(unsigned char cx, unsigned char cy) {
  unsigned char n = light_hours();
  bb_bnum(n > 99 ? cx : cx + 1, cy, n, n > 99 ? 3 : n > 9 ? 2 : 1);
}

static const unsigned char friend_ink[4] = {BB_YELLOW, BB_RED, BB_CYAN,
                                            BB_GREEN};

/* Whose call it is, top left, and how far it is. */
static void draw_call(void) {
  static const char names[4][5] = {"DOT ", "OTTO", "ADA ", "PIP "};
  unsigned char s = stop_idx(wave) & 3, ok = pleased();
  if (call_count == hud_last_call) return;
  hud_last_call = call_count;
  bb_ink(1, 1, 6, 1, friend_ink[s], BB_BLACK);
  bb_ink(1, 2, 3, 1, ok ? BB_LIGHTGREEN : BB_LIGHTGREY, BB_BLACK);
  bb_blit(8, 8, bb_tile_picture(TILE_FRIEND), 1, 8);
  bb_btext(3, 1, names[s]);
  bb_bnum(1, 2, call_count, 1);
  bb_btext(2, 2, "/");
  bb_bnum(3, 2, call_goal, 1);
}

static void draw_hud(void) {
  /* the cannon's two rows: loading, in gold once it can fire, and full */
  static const unsigned char gauge[3][2] = {
    {BB_LIGHTGREY, BB_CYAN}, {BB_YELLOW, BB_ORANGE}, {BB_WHITE, BB_PINK}};
  unsigned char i, r = current_run(), c = p_cannon[0] / 10;
  hud_dirty = 0;
  bb_pen(BB_COPY);
  if (score != hud_last_score) {
    hud_last_score = score;
    bb_bscore(3, 0, score, 7);
  }
  if (r != hud_last_run) {
    hud_last_run = r;
    bb_btext(10, 0, r > 1 ? "X" : "  ");
    if (r > 1) bb_bnum(11, 0, r, 1);
  }
  if (lives != hud_last_lives) {
    hud_last_lives = lives;
    bb_bhearts(35, lives);
  }
  if (said) {
    bb_ink(14, 0, 12, 1, BB_YELLOW, BB_BLACK);
    bb_btext(14, 0, said);
    said = 0;
  }
  if (wave != hud_last_wave) {
    hud_last_wave = wave;
    hud_last_call = 0xff;
    bb_btext(36, 1, "   ");
    show_hours(36, 1);
  }
  draw_call();
  if (c != hud_last_can) { /* the charge: 6 cells of 4 steps */
    hud_last_can = c;
    r = (c >= CANNON_MIN / 10) + (c >= CANNON_MAX / 10);
    for (i = 0; i < 2; ++i) bb_ink(1, 22 + i, 7, 1, gauge[r][i], BB_BLACK);
    for (i = 1; i < 7; ++i) {
      r = c > 4 ? 4 : c;
      bb_blit((int)i * 8, 184, bb_tile_picture(TILE_GAUGE + r), 1, 8);
      c -= r;
    }
  }
  bb_pen(BB_FLIP);
}

/* The tunnel, every other line: eight dim beams from the ring out, a glow in the middle, and black between. A beam's edge is
 * a line through the middle, so on the line dy from there it is at dy times the edge's slope. */
static unsigned char row[40];

/* Dot the pixels x0 to x1 of the line, left and right of the middle. */
static void dot(unsigned int x0, unsigned int x1, unsigned char dots) {
  unsigned char a, b, i;
  if (x0 > 159) return;
  if (x1 > 159) x1 = 159;
  a = (unsigned char)x0 >> 3;
  b = (unsigned char)x1 >> 3;
  for (i = a; i <= b; ++i) {
    unsigned char m = dots;
    if (i == a) m &= 0xff >> ((unsigned char)x0 & 7);
    if (i == b) m &= 0xff << (7 - ((unsigned char)x1 & 7));
    row[20 + i] |= m;
    m = (unsigned char)(m << 4) | (m >> 4); /* mirrored; the dots are even */
    m = (unsigned char)((m & 0x33) << 2) | ((m >> 2) & 0x33);
    row[19 - i] |= (unsigned char)((m & 0x55) << 1) | ((m >> 1) & 0x55);
  }
}

static void draw_tunnel(void) {
  static const unsigned char glow[13] = {26, 25, 25, 25, 24, 24, 23,
                                         21, 20, 18, 16, 13, 10};
  static const unsigned char rim[17] = {34, 34, 34, 33, 33, 32, 32, 31, 30,
                                        29, 27, 26, 24, 22, 19, 16, 11};
  unsigned char dy, dots;
  unsigned int x;
  for (dy = 0; dy < 96; dy += 2) { /* above the middle it is as below */
    memset(row, 0, 40);
    if (dy < 34) { /* the ring is in the way of these */
      x = dy * 171u >> 8;
      if (x < rim[dy >> 1]) x = rim[dy >> 1];
      if (x < dy * 383u >> 8) dot(x, dy * 383u >> 8, 0xff);
      x = dy * 1287u >> 8;
      if (x < rim[dy >> 1]) x = rim[dy >> 1];
      dot(x, 159, 0xff);
    } else {
      dot(0, dy * 51u >> 8, 0xff);
      dot(dy * 171u >> 8, dy * 383u >> 8, 0xff);
    }
    if (dy < 26) dot(0, glow[dy >> 1], 0xff);
    /* but for the call and the way home, at the top, and the cannon, bottom left */
    dots = dy > 80 ? 7 : 0;
    bb_blit((int)dots << 3, CY - dy, row + dots, 20 - dots, 1);
    bb_blit(160, CY - dy, row + 20, dy > 80 ? 11 : 20, 1);
    dots = dy > 71 ? 9 : 0;
    bb_blit((int)dots << 3, CY + dy, row + dots, 20 - dots, 1);
    bb_blit(160, CY + dy, row + 20, 20, 1);
  }
}

/* Draw star i where it has come to. */
static void put_star(unsigned char i) {
  st_x[i] = rx_of(st_ang[i], st_rad[i]);
  st_y[i] = ry_of(st_ang[i], st_rad[i]);
  bb_plot(st_x[i], st_y[i]);
}

static void init_tunnel(void) {
  static const unsigned char tick_ink[3] = {BB_CYAN, BB_ORANGE, BB_PINK};
  unsigned char i, a;
  int x, y;
  in_bmp = 1;
  fl_on = 0;
  bb_bitmap(BB_BLUE, BB_BLACK);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_ink(0, 0, 14, 1, BB_YELLOW, BB_BLACK);
  bb_ink(3, 0, 6, 1, BB_WHITE, BB_BLACK);
  bb_ink(14, 0, 16, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(30, 0, 10, 1, BB_RED, BB_BLACK);
  if (room_dust[STOP_NOW]) bb_ink(14, 8, 12, 11, BB_DARKGREY, BB_BLACK);
  bb_ink(17, 10, 6, 6, BB_RED, BB_BLACK); /* the glow: hotter to the middle */
  bb_ink(18, 12, 4, 2, BB_ORANGE, BB_BLACK);
  bb_ink(19, 11, 2, 4, BB_ORANGE, BB_BLACK);
  bb_ink(31, 1, 9, 1, BB_YELLOW, BB_BLACK);
  bb_ink(31, 2, 9, 1, BB_LIGHTGREY, BB_BLACK);
  bb_pen(BB_DRAW);
  draw_tunnel();
  for (i = 0; i < 64; ++i) {
    bb_plot(rx_of((unsigned char)(i << 2), RIM_R + 8),
            ry_of((unsigned char)(i << 2), RIM_R + 8));
  }
  /* The ring's ticks, and bright dashes that rush by outside the rim */
  for (i = 0; i < 16; ++i) {
    a = (i << 4) + 8;
    x = rx_of(a, 45);
    y = ry_of(a, 45);
    bb_pen(BB_COPY); /* its cell is its own: no beam in its ink */
    bb_btext(x >> 3, y >> 3, " ");
    bb_pen(BB_DRAW);
    bb_line(rx_of(a, 38), ry_of(a, 38), x, y);
    bb_ink(x >> 3, y >> 3, 1, 1, tick_ink[i % 3], BB_BLACK);
  }
  bb_circle(CX, CY, 34);
  for (i = 0; i < 24; ++i) {
    a = (i << 5) + 11 + (i >> 3) * 5; /* in the dark between two beams */
    x = rx_of(a, 70 + (i * 13 & 63));
    y = ry_of(a, 70 + (i * 13 & 63));
    if (y < 26 || y > 172 || x < 4 || x > 315) continue;
    bb_line(x, y, x + (bb_cos(a) >> 4), y + (bb_sin(a) >> 4));
    bb_ink(x >> 3, y >> 3, 1, 1, tick_ink[i % 3], BB_BLACK);
  }
  bb_pen(BB_FLIP);
  for (i = 0; i < STARS; ++i) {
    st_ang[i] = i * 25 + (bb_rnd() & 15);
    st_rad[i] = 8 + i * 7;
    put_star(i);
  }
  bb_pen(BB_COPY);
  bb_blit(8, 0, bb_tile_picture(TILE_COIN), 1, 8);
  bb_btext(32, 2, "TO HOME");
  bb_btext(1, 22, "CANNON");
  hud_last_score = 0xffffffffUL;
  said = 0;
  said_t = 0;
  hud_last_lives = hud_last_run = hud_last_can = hud_last_wave = 0xff;
  draw_hud();
}

/* ---- entity helpers ---- */

static void clear_entities(void) {
  memset(sh_on, 0, sizeof sh_on);
  memset(cn_on, 0, sizeof cn_on);
  memset(f_st, F_OFF, sizeof f_st);
  foe_cap = 8;
  memset(b_on, 0, sizeof b_on);
  memset(h_kind, H_OFF, sizeof h_kind);
  memset(by_on, 0, sizeof by_on);
  star_t = 0;
  memset(sw_alive, 0, sizeof sw_alive);
  memset(sw_settled, 0, sizeof sw_settled);
}

static unsigned char count_bolts(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_BOLTS; ++i)
    if (b_on[i]) ++n;
  return n;
}

static unsigned char count_buoys(void) {
  return by_on[0] + by_on[1] + by_on[2];
}

/* `mn` frames or up to 1.6 times that; 0 if none come. */
static unsigned int rand_interval(unsigned int mn) {
  return mn + (bb_rnd() * (mn * 3 / 5) >> 8);
}

static void reset_stop_counters(void) {
  whole_swirls_got = rock_hits = gates_opened = 0;
  ships_lost_stop = full_cannons_fired = 0;
}

static void start_wave(unsigned char w) {
  wave = w;
  read_stop(stop_idx(w));
  slow_active = slow_wave;
  slow_wave = 0;
  clear_entities();
  sw_spawned = by_phase = rim_phase = 0;
  sw_timer = room_first[STOP_NOW];
  dive_t = wave_dive_frames(w);
  retreat_t = 0;
  rock_t = rand_interval(room_rocks[STOP_NOW]);
  gate_t = rand_interval(room_gates[STOP_NOW]);
  cur_rim_r = RIM_R;
  gstate = ST_PLAY;
  hud_dirty = 1;
}

static void spawn_bolt(unsigned int ang, int r) {
  unsigned char i;
  if (count_bolts() >= wave_max_bolts(wave)) return;
  for (i = 0; b_on[i]; ++i);
  b_on[i] = 1;
  b_ang[i] = ang;
  b_r[i] = r;
}

/* Somewhere on the rim, mostly before the ship, that no rock or gate is near. */
static unsigned int pick_lane_ang(void) {
  unsigned char tries, i;
  unsigned int a;
  for (tries = 32; tries; --tries) {
    a = bb_rnd() << 8;
    if (bb_rnd() < 170) a = p_ang[0] + (int)(a >> 3) - 4096; /* near the ship */
    for (i = 0; i < MAX_HAZ; ++i)
      if (h_kind[i] && ang_dist(a, h_ang[i]) < LANE_GAP) break;
    if (i == MAX_HAZ) break;
  }
  return a;
}

static unsigned char spawn_hazard(unsigned char kind, unsigned int ang,
                                  unsigned char warn) {
  unsigned char i;
  for (i = 0; i < MAX_HAZ; ++i) {
    if (h_kind[i]) continue;
    h_kind[i] = kind;
    h_st[i] = warn ? HS_WARN : HS_MOVE;
    h_posts[i] = 3;
    h_t[i] = 50;
    h_ang[i] = ang;
    h_r[i] = kind == H_ROCK ? 51 : 82;
    break;
  }
  return i;
}

/* Foe i flies in this way from here, after a wait. */
static void send_foe(unsigned char i, unsigned char pat, unsigned char back,
                     unsigned int from, unsigned char wait) {
  f_st[i] = wait ? F_QUEUE : F_ENTER;
  f_pat[i] = pat;
  f_flags[i] = back;
  f_t[i] = wait;
  f_from[i] = from;
  f_r[i] = 0;
  if (i >= foe_cap) foe_cap = i + 1;
}

/* Eight foes one after another, or in pairs that mirror each other: out of the middle about before the ship, or in from
 * outside on its far side. */
static void spawn_swirl_at(unsigned char sw_id, unsigned char pat,
                           unsigned char mirrored) {
  unsigned char i, k = 0, back = bb_rnd() & FF_BACK;
  unsigned int from =
    p_ang[0] + (pat == PAT_D ? 32768u : bb_rnd() * 98u - 12544u);
  sw_alive[sw_id] = 8;
  sw_settled[sw_id] = 0;
  for (i = 0; i < MAX_FOES && k < 8; ++i) {
    if (f_st[i]) continue;
    f_swirl[i] = sw_id;
    f_home[i] = (sw_id * 8 + k) * 2048u;
    if (mirrored)
      send_foe(i, pat, back ^ (k & 1), from, (k >> 1) * 12);
    else
      send_foe(i, pat, back, from, k * 6);
    if (k == 2) f_flags[i] |= FF_SHOOTER;
    ++k;
  }
}

static void spawn_next_swirl(void) {
  spawn_swirl_at(sw_spawned, way_in((wave - 1) % 3, sw_spawned),
                 room_mirror[STOP_NOW]);
  sw_timer = ++sw_spawned == 2 ? room_third[STOP_NOW] : room_next[STOP_NOW];
}

/* They bob on a line across the ship's way. */
static void move_buoys(void) {
  unsigned char i, w = by_turn += 2;
  for (i = 0; i < 3; ++i, w += 85) {
    by_ang[i] = by_mid + (i - 1) * 3755 + bb_sin(w + 64) * 6;
    by_r[i] = 594 + (bb_sin(w) >> 1) - (bb_sin(w) >> 3);
  }
}

static void spawn_buoys(void) {
  by_on[0] = by_on[1] = by_on[2] = 1;
  by_mid = p_ang[0];
  by_turn = 0;
  by_phase = 2;
  by_timer = 360;
  by_wait = 90;
  by_next = 1;
  move_buoys();
}

/* ---- player hurt & death ---- */

static void centred(unsigned char y, const char *s, unsigned char ink) {
  unsigned char n = strlen(s), x = (40 - n) >> 1;
  bb_ink(x, y, n, 1, ink, BB_BLACK);
  bb_btext(x, y, s);
}

/* A dark plate in the middle for the last words, and nothing before it. */
static void plate(const char *s, unsigned char ink) {
  bb_spr_all_hide();
  bb_pen(BB_ERASE);
  bb_fill(56, 80, 208, 56);
  bb_pen(BB_COPY);
  centred(11, s, ink);
}

static void hurt_player(void) {
  if (dead_t || invuln_t || gstate != ST_PLAY) return;
  bb_sfx(SFX_BOOM);
  hud_dirty = 1;
  if (shield) {
    shield = 0;
    invuln_t = 58; /* to get clear */
    return;
  }
  ++ships_lost_stop;
  swirl_streak = dbl_shot = p_cannon[0] = p_cannon[1] = 0;
  dead_t = 72;
  if (--lives) return;
  gstate = ST_CONTINUE;
  state_t = 450;
  dead_t = 40; /* until fire counts */
  draw_hud();
  plate("CONTINUE?", BB_WHITE);
  centred(13, "9", BB_YELLOW);
}

/* Hurt if this comes to the rim where the ship is: so wide as is seen, 137 to a
 * pixel. (A bolt hit from 17 pixels beside the ship.) */
static void at_rim(unsigned int ang, unsigned int wide) {
  if (ang_dist(ang, p_ang[0]) <= wide ||
      (two_player && ang_dist(ang, p_ang[1]) <= wide))
    hurt_player();
}

/* ---- kill foe / buoy / gate / rock ---- */

static void boom(unsigned int ang, int r) {
  unsigned char rr = rad_px(r), a = ang >> 8;
  boom_next ^= 1;
  boom_t[boom_next] = BOOM_LONG;
  boom_x[boom_next] = rx_of(a, rr);
  boom_y[boom_next] = ry_of(a, rr);
}

static void charge(unsigned char p) {
  if (p_cannon[p] < CANNON_MAX) p_cannon[p] += 10;
}

/* Some of this swirl got away: the run is over. */
static void settled(unsigned char sw) {
  sw_settled[sw] = 1;
  swirl_streak = 0;
  hud_dirty = 1;
}

/* It falls to the far side of the ring from the ship, by turns to the left and to the right. */
static void send_star(void) {
  star_t = 1;
  star_ang = p_ang[0] + (swirl_streak & 1 ? 23990u : 41546u);
  call_out("CATCH A STAR");
  bb_sfx(SFX_STAR);
}

static void kill_foe(unsigned char i) {
  unsigned char sw = f_swirl[i], in = f_st[i] < F_SETTLED;
  boom(f_ang[i], f_r[i]);
  f_st[i] = F_OFF;
  if (gstate == ST_BONUS) {
    blast(100, f_ang[i], f_r[i]);
    if (++bn_kills < 8) return;
    call_out("WHOLE FLIGHT");
    add_score(++bn_cleared == 4 ? 6000 : 1000);
    return;
  }
  blast((f_r[i] < 342   ? 150
         : f_r[i] < 683 ? 100
                        : 50) *
          current_run(),
        f_ang[i], f_r[i]);
  charge(0);
  if (two_player) charge(1);

  if (!sw_alive[sw] || sw_settled[sw]) return;
  if (!in) {
    settled(sw);
    return;
  }
  if (--sw_alive[sw]) return;
  ++swirl_streak; /* the whole swirl before it settled */
  ++whole_swirls_got;
  call_out("WHOLE SWIRL ");
  add_score(current_run() * 500);
  if (swirl_streak % 3 == 0) send_star();
}

static void kill_buoy(unsigned char i) {
  by_on[i] = 0;
  blast(count_buoys() ? 200 : 1000, by_ang[i], by_r[i]);
  if (i == 1) {
    dbl_shot = 1;
    call_out("DOUBLE SHOT ");
  }
}

/* A gate with a post gone is open (4). */
static void hit_gate_post(unsigned char i, unsigned char post) {
  h_posts[i] &= ~post;
  if (!(h_posts[i] & 4)) ++gates_opened;
  h_posts[i] |= 4;
  if (h_posts[i] == 4) h_kind[i] = H_OFF;
  blast(200, h_ang[i], h_r[i]);
}

/* ---- ship controls & firing ---- */

static void update_ship(unsigned char p, unsigned char j) {
  /* the way for each up, down, left and right: 0 is 3 o'clock, 2 is 6 */
  static const unsigned char ways[16] = {0, 6, 2, 0, 4, 5, 3, 4,
                                         0, 7, 1, 0, 0, 6, 2, 0};
  unsigned int target, dist;
  signed char dir;
  int v = p_vel[p];

  j &= BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT;
  if ((j & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN)) j &= ~(BB_UP | BB_DOWN);
  if (j && (j & (BB_LEFT | BB_RIGHT)) != (BB_LEFT | BB_RIGHT)) {
    target = ways[j] * 8192u;
    dist = ang_dist(target, p_ang[p]);
    if (j != p_last_dir[p]) p_orbit[p] = dist < 2048; /* there: go round */
    dir = 1;
    if (!p_orbit[p]) {
      if (dist <= (unsigned int)ship_speed) {
        p_ang[p] = target;
        v = dir = 0;
      } else if ((unsigned short)(target - p_ang[p]) > 32768u) {
        dir = -1;
      }
    }
    v = bb_clamp(v + dir * 135, -ship_speed, ship_speed);
  } else {
    p_orbit[p] = 0;
    v = v > 170 ? v - 170 : v < -170 ? v + 170 : 0;
  }
  p_vel[p] = v;
  p_ang[p] += v;
  p_last_dir[p] = j;
}

static void fire_shot(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i]) continue;
    sh_on[i] = 1 + dbl_shot;
    sh_ang[i] = p_ang[p];
    sh_r[i] = 1024;
    p_fire_cd[p] = fire_wait;
    bb_sfx(SFX_PEW);
    return;
  }
}

/* Up and down at once fires the cannon, and so does fire held for a second. */
static unsigned char wants_cannon(unsigned char p, unsigned char j) {
  return p_cannon[p] >= CANNON_MIN &&
         (p_fire_hold[p] == 50 || (j & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN));
}

/* One wave for those that fire: two at once make a wider one. */
static void fire_cannon(unsigned char p0, unsigned char p1) {
  unsigned char p, c, full = 0, from = !p0;
  unsigned int sweep = 0;
  for (p = 0; p < 2; ++p) {
    if (!(p ? p1 : p0)) continue;
    c = p_cannon[p];
    if (c == CANNON_MAX) full = 1;
    sweep += 2048 + c * 22 + c * 3 / 4;
    p_cannon[p] = 0;
  }
  if (!sweep) return;
  full_cannons_fired += full;
  cn_on[from] = 1;
  cn_ang[from] = p_ang[from];
  cn_sweep[from] = sweep;
  cn_r[from] = 1024;
  bb_sfx(SFX_CANNON);
  hud_dirty = 1;
}

static void fly_ship(unsigned char p, unsigned char j) {
  update_ship(p, j);
  if (p_fire_cd[p]) --p_fire_cd[p];
  if (!(j & BB_FIRE)) {
    p_fire_hold[p] = 0;
    return;
  }
  if (!p_fire_cd[p]) fire_shot(p);
  if (p_fire_hold[p] < 255) ++p_fire_hold[p];
}

/* ---- bonus flight & friend calls ---- */

/* Four pairs that mirror each other, on one of the ways in. */
static void spawn_bonus_flight(void) {
  unsigned char i, s = stop_idx(wave), way;
  read_stop((s + bn_flight) & 7); /* a way in from another stop */
  way = way_in(0, bn_flight);
  bn_kills = 0;
  for (i = 0; i < 8; ++i)
    send_foe(i, way, i & 1, bn_flight * 16384u + s * 10430u, (i >> 1) * 14);
}

static void start_bonus(void) {
  clear_entities();
  gstate = ST_BONUS;
  bn_flight = bn_cleared = 0;
  spawn_bonus_flight();
  bb_btext(13, 2, "BONUS FLIGHT");
}

/* ---- the cards between the stops ---- */

/* A dark card with the stop's little planet and its name */
static void open_card(void) {
  unsigned char s = STOP_NOW, i;
  bb_spr_all_hide();
  bb_bitmap(BB_LIGHTGREY, BB_BLACK);
  bb_pen(BB_DRAW);
  for (i = 0; i < 40; ++i) bb_plot(bb_rnd() + 32, bb_rnd() % 200u);
  bb_ink(17, 3, 6, 6, room_planet[s], BB_BLACK);
  bb_disc(160, 48, 20);
  bb_pen(BB_FLIP);
  bb_disc(152, 40, 4);
  bb_disc(167, 52, 6);
  bb_disc(155, 58, 2);
  bb_pen(BB_COPY);
  centred(11, room_title[s], BB_YELLOW);
}

static void hours_to_go(void) {
  centred(21, "    LIGHT HOURS TO GO", BB_ORANGE);
  show_hours(9, 21);
}

/* Before a stop: what it is, and what a friend asks. */
static void brief(void) {
  gstate = ST_BRIEF;
  state_t = 175;
  open_card();
  centred(13, room_hint[STOP_NOW], BB_WHITE);
  centred(17, room_asks[STOP_NOW], friend_ink[stop_idx(wave) & 3]);
  hours_to_go();
}

/* After it: the bonus flights, and the friend's thanks. */
static void thanks(unsigned char ok) {
  static const char *const sends[4] = {
    "COFFEE: A SHIELD", "TOOLBOX: DOUBLE SHOT", "FUSE: FULL CANNON",
    "BLANKET: A SLOWER WAVE"};
  static const char *const names[4] = {"DOT:", "OTTO:", "ADA:", "PIP:"};
  unsigned char s = stop_idx(wave) & 3;
  open_card();
  centred(13, "BONUS FLIGHTS  /4", BB_WHITE);
  bb_bnum(25, 13, bn_cleared, 1);
  centred(15, names[s], friend_ink[s]);
  centred(17, ok ? "THANKS! SENDING" : "NEVER MIND.", BB_WHITE);
  centred(19, ok ? sends[s] : "WE ARE STILL WITH YOU", BB_YELLOW);
  if (wave == 12) {
    centred(21, "HALF WAY HOME.", BB_LIGHTGREEN);
    centred(23, "FIRE WHEN YOU ARE READY", BB_WHITE);
  } else {
    hours_to_go();
  }
}

static void finish_bonus_and_friend(void) {
  unsigned char ok = pleased(), gift = room_gift[STOP_NOW];
  clear_entities();
  if (ok) {
    add_score(2000);
    if (gift == 1) shield = 1;
    if (gift == 2) dbl_shot = 1;
    if (gift == 3) p_cannon[0] = CANNON_MAX;
    if (gift == 4) slow_wave = 1;
  }
  gstate = ST_FRIEND;
  state_t = 200;
  thanks(ok);
}

/* ---- per-frame simulation ---- */

/* Within d of each other. */
#define NEAR(a, b, d) ((unsigned int)((a) - (b) + (d)) <= 2 * (d))

static unsigned int a; /* the shot's or cannon wave's place */
static int r;

static unsigned char shot_hits(unsigned int wide) {
  static unsigned char j, post;
  static int off;
  for (j = 0; j < foe_cap; ++j) {
    if (f_st[j] < F_ENTER) continue;
    off = r - f_r[j] + 65; /* first the depth: that rules out the most */
    if ((unsigned int)off > 130 || ang_dist(a, f_ang[j]) > wide) continue;
    kill_foe(j);
    return 1;
  }
  for (j = 0; j < 3; ++j) {
    if (!by_on[j] || !NEAR(r, by_r[j], 50) || ang_dist(a, by_ang[j]) > 2400)
      continue;
    kill_buoy(j);
    return 1;
  }
  for (j = 0; j < MAX_HAZ; ++j) {
    if (!h_kind[j] || h_st[j] != HS_MOVE || !NEAR(r, h_r[j], 55)) continue;
    if (h_kind[j] == H_ROCK) {
      if (ang_dist(a, h_ang[j]) > 2600) continue;
      ++rock_hits;
      hud_dirty = 1;
      bb_sfx(SFX_PEW);
      return 1;
    }
    for (post = 1; post < 3; ++post) {
      off = post == 1 ? -(int)GATE_HALF : (int)GATE_HALF;
      if (!(h_posts[j] & post) || ang_dist(a, h_ang[j] + off) > 2400) continue;
      hit_gate_post(j, post);
      return 1;
    }
  }
  return 0;
}

/* Shots go every second frame, twice as far; so do the foes, in the others. */
static void update_shots_and_cannons(void) {
  static unsigned char i, j;
  unsigned int half;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i]) continue;
    sh_r[i] = r = sh_r[i] - 58;
    a = sh_ang[i];
    /* a foe is six to nine pixels to a side, wherever it is */
    half = r < 300 ? 2100 : r < 450 ? 1700 : r < 650 ? 1350 : 1250;
    if (sh_on[i] == 2) half += 1000;
    if (r <= 0 || shot_hits(half)) sh_on[i] = 0;
  }
  for (i = 0; i < MAX_CANNONS; ++i) {
    if (!cn_on[i]) continue;
    cn_r[i] = r = cn_r[i] - 27; /* half as fast as a shot */
    a = cn_ang[i];
    half = cn_sweep[i] >> 1;
    for (j = 0; j < foe_cap; ++j)
      if (f_st[j] >= F_ENTER && f_r[j] >= r && ang_dist(a, f_ang[j]) <= half)
        kill_foe(j);
    for (j = 0; j < MAX_BOLTS; ++j)
      if (b_on[j] && b_r[j] >= r && ang_dist(a, b_ang[j]) <= half) b_on[j] = 0;
    for (j = 0; j < MAX_HAZ; ++j) {
      if (h_kind[j] != H_ROCK || h_st[j] != HS_MOVE || h_r[j] < r ||
          ang_dist(a, h_ang[j]) > half)
        continue;
      h_kind[j] = H_OFF;
      blast(300, h_ang[j], h_r[j]);
    }
    if (r <= 0) cn_on[i] = 0;
  }
}

/* A foe shoots straight out, once, while it is deep. */
static void foe_shoots(unsigned char i) {
  if (f_flags[i] & FF_FIRED || f_r[i] > 635 || dead_t) return;
  f_flags[i] |= FF_FIRED;
  spawn_bolt(f_ang[i], f_r[i]);
}

/* On along its way in. Is it at the end? */
static unsigned char enter(unsigned char i, unsigned int step) {
  static unsigned char at, pat, by;
  if (f_st[i] == F_QUEUE) {
    if (!(f_t[i] -= 2)) f_st[i] = F_ENTER;
    return 0;
  }
  f_t[i] += step;
  if (f_t[i] < step) return 1;
  at = f_t[i] >> 8;
  pat = f_pat[i];
  by = way_turn[pat][at];
  f_ang[i] =
    f_from[i] + ((f_flags[i] & FF_BACK ? (unsigned char)-by : by) << 8);
  f_r[i] = way_out[pat][at] << 3;
  return 0;
}

static void start_join(unsigned char i) {
  f_st[i] = F_JOIN;
  f_t[i] = 0;
}

/* The place it has in the ring that goes round and breathes. */
static unsigned short home_ang;
static int home_r;
static void find_home(unsigned char i) {
  home_ang = gather_ang + f_home[i];
  home_r = 154 + (bb_sin(gather_t) >> 2);
  if (f_home[i] & 2048) home_r += 77;
}

/* It aims at the ship, but sways across on its way. */
static void start_dive(unsigned char i) {
  int by = (short)(p_ang[two_player && i & 1] - f_ang[i]) >> 8;
  by = by < 0 ? bb_clamp(by, -81, -8) : bb_clamp(by, 8, 81);
  f_turn[i] = by;
  f_from[i] = f_ang[i];
  f_deep[i] = f_r[i] >> 3;
  f_st[i] = F_DIVE;
  f_flags[i] &= ~FF_FIRED;
  f_t[i] = 0;
}

static void dive(unsigned char i) {
  static unsigned char at;
  static int by;
  f_t[i] += dive_step;
  if (f_t[i] < dive_step) { /* out, and in again from the middle */
    f_ang[i] = gather_ang + f_home[i];
    f_r[i] = 0;
    start_join(i);
    return;
  }
  at = f_t[i] >> 8;
  by = bb_sin(at) * 23;
  if (f_turn[i] < 0) by = -by;
  f_ang[i] = f_from[i] + f_turn[i] * way_turn[DIVE][at] + by;
  f_r[i] = (f_deep[i] << 3) +
           ((unsigned int)(173 - f_deep[i]) * way_out[DIVE][at] >> 5);
  if (f_r[i] >= 350) foe_shoots(i);
}

/* Any foe that is settled; there is one. */
static unsigned char any_settled(void) {
  unsigned char i = bb_rnd() & (MAX_FOES - 1);
  while (f_st[i] != F_SETTLED) i = (i + 1) & (MAX_FOES - 1);
  return i;
}

/* Foe i hurts the ship it flies into. */
static void ram(unsigned char i) {
  if (f_r[i] >= 960 && f_r[i] <= 1060) at_rim(f_ang[i], 1500);
}

static void update_foes(void) {
  static unsigned char i, k, active, ready, entering;
  unsigned int wait;
  refresh_wave_cache();
  gather_ang += 250;
  gather_t += 2;
  active = ready = entering = 0;
  for (i = 0; i < foe_cap; ++i) {
    if (!f_st[i]) continue;
    ++active;
    switch (f_st[i]) {
    case F_QUEUE:
    case F_ENTER:
      ++entering;
      if (enter(i, entry_step)) {
        start_join(i);
      } else if (f_pat[i] == PAT_D) {
        ram(i);
      } else if (wave > 1 && f_flags[i] & FF_SHOOTER && f_t[i] >= 37000u) {
        foe_shoots(i);
      }
      break;
    case F_JOIN:
      find_home(i);
      f_ang[i] += (short)(home_ang - f_ang[i]) >> 2;
      f_r[i] += (home_r - f_r[i]) >> 2;
      if (!sw_settled[f_swirl[i]]) ++entering;
      if (++f_t[i] < 15) break;
      f_st[i] = F_SETTLED;
      if (sw_settled[f_swirl[i]]) break;
      for (k = 0; k < foe_cap; ++k) /* the last of its swirl? */
        if (f_swirl[k] == f_swirl[i] && f_st[k] && f_st[k] < F_SETTLED) break;
      if (k == foe_cap) settled(f_swirl[i]);
      break;
    case F_SETTLED:
      ++ready;
      find_home(i);
      f_ang[i] = home_ang;
      f_r[i] = home_r;
      break;
    case F_GLOW: /* it shivers */
      find_home(i);
      f_ang[i] = home_ang;
      f_r[i] = home_r + (f_t[i] & 4 ? 20 : -20);
      if (!(f_t[i] -= 2)) start_dive(i);
      break;
    case F_DIVE:
      dive(i);
      ram(i);
      break;
    default: /* away into the dark */
      f_ang[i] += 417;
      if ((f_r[i] -= 8) <= 0) f_st[i] = F_OFF;
    }
  }

  if (dive_t < 3 || !(dive_t -= 2)) {
    if (!ready || dead_t) {
      dive_t = 16;
    } else if (retreat_t < 850) {
      wait = wave_dive_frames(wave);
      dive_t = sw_spawned < 4 || entering ? wait * 3 / 2
               : active <= 5              ? wait / 2
                                          : wait;
      for (k = wave_max_divers(wave); k && ready; --k, --ready) {
        i = any_settled();
        f_st[i] = F_GLOW;
        f_t[i] = 50;
      }
    }
  }

  if (sw_spawned < 4) return;
  if (!active) {
    if (star_t) return; /* time to fetch it */
    gstate = wave % 3 ? ST_WAVE_CLEAR : ST_STOP_INTRO;
    state_t = wave % 3 ? 45 : 160;
  } else if (!entering) {
    if (!by_phase) { /* the buoys come */
      by_phase = 1;
      by_timer = 50;
    }
    if ((retreat_t += 2) >= 868) { /* and those still here leave, one by one */
      retreat_t -= 18;
      if (ready) f_st[any_settled()] = F_LEAVE;
    }
  }
}

/* Nothing here can hurt; those that are not shot fly their figure and go. */
static void update_bonus(void) {
  unsigned char i, left = 0;
  for (i = 0; i < 8; ++i) {
    if (!f_st[i]) continue;
    ++left;
    if (enter(i, 740)) f_st[i] = F_OFF;
  }
  if (left) return;
  if (++bn_flight == 4)
    finish_bonus_and_friend();
  else
    spawn_bonus_flight();
}

static void update_hazard(unsigned char i) {
  if (h_st[i] == HS_WARN) {
    if (--h_t[i] == 0) h_st[i] = HS_MOVE;
    return;
  }
  h_r[i] += RUSH(h_kind[i] == H_ROCK, h_r[i]); /* at the rim in 2 s */
  if (h_r[i] < 980) return;
  if (h_kind[i] == H_ROCK)
    at_rim(h_ang[i], 1850);
  else if (!(h_posts[i] & 4))
    at_rim(h_ang[i], GATE_HALF);
  h_kind[i] = H_OFF;
}

/* A WICKED bolt bends toward the nearest ship, a radian a second. */
#define BEND 209
static void bend(unsigned char i) {
  unsigned int a = b_ang[i];
  unsigned char p = two_player && ang_dist(a, p_ang[1]) < ang_dist(a, p_ang[0]);
  if ((unsigned short)(p_ang[p] - a) < 0x8000u)
    a += BEND;
  else
    a -= BEND;
  b_ang[i] = a;
}

static void update_bolts_hazards_buoys(void) {
  unsigned char i;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!b_on[i]) continue;
    b_r[i] += RUSH(0, b_r[i]);
    if (bb_ai_level == BB_WICKED) bend(i);
    if (b_r[i] < 980) continue;
    at_rim(b_ang[i], 1000);
    b_on[i] = 0;
  }

  if (rock_t && --rock_t == 0) {
    spawn_hazard(H_ROCK, pick_lane_ang(), 1);
    rock_t = rand_interval(room_rocks[STOP_NOW]);
  }
  if (gate_t && --gate_t == 0) {
    spawn_hazard(H_GATE, pick_lane_ang(), 1);
    gate_t = rand_interval(room_gates[STOP_NOW]);
  }
  for (i = 0; i < MAX_HAZ; ++i)
    if (h_kind[i]) update_hazard(i);

  if (by_phase == 1) {
    if (--by_timer == 0) spawn_buoys();
  } else if (by_phase == 2) {
    move_buoys();
    if (--by_wait == 0) { /* they shoot in turn */
      by_wait = 75;
      if (by_on[by_next]) spawn_bolt(by_ang[by_next], by_r[by_next]);
      if (++by_next == 3) by_next = 0;
    }
    if (--by_timer == 0) {
      memset(by_on, 0, sizeof by_on);
      by_phase = 3;
    }
  }
}

/* It is quicker the further out it is, rests on the rim, and is caught there: that fills the cannon. A run that has ended
 * since pays as the first three. */
static void move_star(void) {
  unsigned int q = star_t * star_t >> 4;
  unsigned char p;
  star_r = star_t < STAR_FALL ? q - (q >> 4) - (q >> 5) : 1024;
  if (++star_t > STAR_GONE) star_t = 0;
  if (star_r < 940 || dead_t) return;
  for (p = 0; p <= two_player; ++p) {
    if (ang_dist(star_ang, p_ang[p]) > 1773) continue;
    star_t = 0;
    p_cannon[p] = CANNON_MAX;
    blast(2000 * bb_clamp(swirl_streak / 3, 1, 4), star_ang, 1024);
    bb_sfx(SFX_CAUGHT);
    return;
  }
}

/* ---- rendering ---- */

/* What the five sprites from SLOT_FOE on show: explosions first, then all else in turn, going on each frame where the
 * last one stopped, so that a crowd flickers but nothing stays unseen. */
#define FIXED (3 + MAX_BOLTS + 2 * MAX_HAZ)

/* The picture of a foe, a rock and the like: small far in, larger to the rim. */
static unsigned char by_depth(unsigned char image, unsigned char r) {
  return r < 26 ? image : r < 50 ? image + 1 : image + 2;
}

static void ship_sprite(unsigned char slot, unsigned int ang) {
  unsigned char a = ang >> 8;
  bb_spr(slot, SPR_SHIP_0 + ((unsigned char)(a + 8) >> 4),
         rx_of(a, cur_rim_r) - 12, ry_of(a, cur_rim_r) - 10);
}

static void show_others(void) {
  static unsigned char next, odd;
  unsigned char slot = SLOT_FOE, all = FIXED + foe_cap, n, i, r, image, color,
                a;
  unsigned int ang;
  int depth;
  for (i = 0; i < BOOMS; ++i) {
    if (!boom_t[i]) continue;
    --boom_t[i];
    n = boom_t[i];
    bb_spr(slot,
           n > 11  ? SPR_BOOM_1
           : n > 5 ? SPR_BOOM_2
                   : SPR_BOOM_3,
           boom_x[i] - 24, boom_y[i] - 21);
    bb_spr_size(slot, 1, 1);
    ++slot;
  }
  if (star_t && (star_t < STAR_GONE - 40 || bb_frames & 4)) {
    r = rad_px(star_r);
    a = star_ang >> 8;
    bb_spr(slot, r < 40 ? SPR_STAR_FAR : SPR_STAR_NEAR, rx_of(a, r) - 12,
           ry_of(a, r) - 10);
    bb_spr_size(slot, 0, 0);
    if (bb_frames & 8) bb_spr_color(slot, BB_WHITE);
    ++slot;
  }
  odd ^= 1; /* the points take turns with the rest */
  if (odd && bb_pop_show(slot, SPR_POINTS)) bb_spr_size(slot++, 0, 0);
  for (n = 0; n < all && slot < 8; ++n) {
    i = next;
    if (++next >= all) next = 0;
    if (i < 3) {
      if (!by_on[i]) continue;
      ang = by_ang[i];
      depth = by_r[i];
      image = SPR_FOE_FAR;
      color = i == 1 ? BB_YELLOW : BB_CYAN;
    } else if ((i -= 3) < MAX_BOLTS) {
      if (!b_on[i]) continue;
      ang = b_ang[i];
      depth = b_r[i];
      image = SPR_BOLT;
      color = BB_PINK;
    } else if ((i -= MAX_BOLTS) < 2 * MAX_HAZ) {
      a = i & 1; /* a gate has two posts, a rock is one */
      i >>= 1;
      if (h_kind[i] == H_OFF || (h_st[i] == HS_WARN && bb_frames & 4)) continue;
      ang = h_ang[i];
      depth = h_r[i];
      image = SPR_ROCK_FAR;
      color = BB_LIGHTGREY;
      if (h_kind[i] == H_GATE) {
        if (!(h_posts[i] & (a + 1))) continue;
        ang = a ? ang + GATE_HALF : ang - GATE_HALF;
        color = BB_CYAN;
      } else if (a)
        continue;
    } else {
      i -= 2 * MAX_HAZ;
      if (f_st[i] < F_ENTER || f_r[i] > 1100) continue;
      if (f_r[i] < 240 && room_dust[STOP_NOW]) continue;
      ang = f_ang[i];
      depth = f_r[i];
      image = SPR_FOE_FAR;
      color = f_st[i] == F_GLOW ? BB_WHITE : BB_ORANGE;
    }
    r = rad_px(depth);
    a = ang >> 8;
    bb_spr(slot, image == SPR_BOLT ? image : by_depth(image, r),
           rx_of(a, r) - 12, ry_of(a, r) - 10);
    bb_spr_size(slot, 0, 0);
    bb_spr_color(slot, color);
    ++slot;
  }
  for (; slot < 8; ++slot) bb_spr_hide(slot);
}

/* The cannon's flash, from the ship to the middle: drawn, or drawn again to
 * take it away. */
static void flip_flash(void) {
  bb_line(fl_x0, fl_y0, CX, CY);
  fl_on ^= 1;
}

static void render_play(void) {
  unsigned char i, k, at, deep;
  if (fl_on) flip_flash();

  i = bb_frames & 7; /* a star each frame rushes on */
  bb_plot(st_x[i], st_y[i]);
  st_rad[i] += 7;
  if (st_rad[i] >= cur_rim_r) {
    st_rad[i] = 6;
    st_ang[i] = bb_rnd();
  }
  put_star(i);

  if (room_narrow[STOP_NOW]) /* the rim draws in and out */
    cur_rim_r = RIM_R - 9 - (bb_sin(++rim_phase) >> 4);

  if (dead_t || (invuln_t && bb_frames & 2)) {
    bb_spr_hide(SLOT_P1);
  } else {
    ship_sprite(SLOT_P1, p_ang[0]);
    if (shield) bb_spr_color(SLOT_P1, BB_CYAN);
  }
  if (two_player && !dead_t) {
    ship_sprite(SLOT_P2, p_ang[1]);
    bb_spr_color(SLOT_P2, BB_YELLOW);
  } else {
    bb_spr_hide(SLOT_P2);
  }

  /* The shots take turns on their sprite */
  for (k = 0; k < MAX_SHOTS; ++k) {
    i = (bb_frames + k) & (MAX_SHOTS - 1);
    if (!sh_on[i]) continue;
    deep = rad_px(sh_r[i]);
    at = sh_ang[i] >> 8;
    bb_spr(SLOT_SHOT, SPR_SHOT, rx_of(at, deep) - 2, ry_of(at, deep) - 2);
    break;
  }
  if (k == MAX_SHOTS) bb_spr_hide(SLOT_SHOT);

  if (cn_on[0]) {
    at = cn_ang[0] >> 8;
    fl_x0 = rx_of(at, cur_rim_r);
    fl_y0 = ry_of(at, cur_rim_r);
    flip_flash();
  }
  show_others();
  if (said_t && --said_t == 0) {
    said = "            ";
    hud_dirty = 1;
  }
  if (hud_dirty && (bb_frames & 3) == 0) draw_hud();
}

/* ---- new game / title ---- */

/* Three lives and no points: a new game, or one that goes on. */
static void refill(void) {
  score = 0;
  next_extra = 20000UL;
  lives = 3;
}

/* Ship p comes to its place: at 6 o'clock, the second at 12. */
static void bring_ship(unsigned char p) {
  p_ang[p] = p ? 49152u : 16384;
  p_vel[p] = p_cannon[p] = 0;
}

static void start_new_game(void) {
  refill();
  dbl_shot = shield = swirl_streak = slow_wave = used_continue = 0;
  dead_t = invuln_t = 0;
  bring_ship(0);
  bring_ship(1);
  reset_stop_counters();
  start_wave(1);
  brief();
}

static void run_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  if (in_bmp) bb_textmode();
  in_bmp = 0;
  bb_room(ROOM_TITLE);
  bb_music(SONG_SHED);
  bb_show_best(14, 20, (unsigned int)(best / 10));
  bb_text(6, 17, BB_JOIN_TEXT, BB_GREY);
  two_player = 0; /* (one may have joined the last game) */
  for (;;) {
    bb_frame();
    bb_ai_choice(11);
    bb_press_fire(22, BB_WHITE);
    bb_spr(SLOT_P1, SPR_SHIP_0 + ((unsigned char)(bb_frames >> 2) & 15), 148,
           142);
    if (bb_btnp(BB_FIRE)) break;
  }
  bb_player_one();
}

/* ---- main loop ---- */

static void play(void) {
  unsigned char j = two_player ? bb_joy1_now : bb_joy_now;
  if (!two_player && bb_join2()) {
    two_player = 1;
    bring_ship(1);
  }
  if (dead_t) {
    if (--dead_t == 0) invuln_t = 110;
  } else {
    if (invuln_t) --invuln_t;
    fly_ship(0, j);
    if (two_player) fly_ship(1, bb_joy2_now);
    fire_cannon(wants_cannon(0, j), two_player && wants_cannon(1, bb_joy2_now));
  }
  if (turn ^= 1) update_shots_and_cannons();
  if (gstate == ST_BONUS) {
    if (!turn) update_bonus();
    return;
  }
  if (sw_spawned < 4 && --sw_timer == 0) spawn_next_swirl();
  if (!turn) update_foes();
  update_bolts_hazards_buoys();
  if (star_t) move_star();
}

static void next_stop(void) {
  reset_stop_counters();
  start_wave(wave + 1);
  brief();
}

/* How far it got, and the best trip yet. */
static void game_over(void) {
  plate("GAME  OVER", BB_RED);
  centred(13, "    LIGHT HOURS FROM HOME", BB_ORANGE);
  show_hours(7, 13);
  if (score > record) {
    if (record) centred(15, "NEW BEST!", BB_YELLOW);
    record = score;
  } else {
    centred(15, "BEST      ", BB_YELLOW);
    bb_bscore(20, 15, record, 7);
  }
}

/* The garden at home, painted in the room; the sky behind it goes from black to pink, and its light is on their faces. */
static void come_home(void) {
  static const unsigned char sky[6][2] = {{0, BB_BLACK},  {5, BB_BLUE},
                                          {9, BB_PURPLE}, {13, BB_RED},
                                          {16, BB_PINK},  {19, BB_DARKGREY}};
  unsigned char i;
  if (pleased()) add_score(2000);
  if (!used_continue) add_score(20000);
  if (score > best) best = score;
  record = best;
  gstate = ST_HOME;
  state_t = 100; /* until fire counts */
  bb_splits_clear();
  bb_spr_all_hide();
  bb_textmode();
  in_bmp = 0;
  bb_room(ROOM_HOME);
  for (i = 0; i < 6; ++i) bb_split(i, sky[i][0], sky[i][1], BB_BLACK);
  bb_splits_on(6);
  bb_score(20, 6, (unsigned int)(score / 10), 1, BB_WHITE);
  if (!used_continue) bb_text(15, 8, "ONE COIN!", BB_YELLOW);
  bb_poke(0xd026, BB_PINK);
  bb_spr(SLOT_P1, SPR_SHIP_4, 136, 156);
  bb_spr_size(SLOT_P1, 1, 1);
}

/* The four friends hop on the lawn, under fireworks. */
static void at_home(void) {
  static const unsigned char at[4] = {76, 104, 212, 240};
  static unsigned char x[3], y[3];
  unsigned char i, t = (unsigned char)bb_frames;
  signed char hop;
  for (i = 0; i < 4; ++i) {
    hop = bb_sin((unsigned char)(t * 4 + i * 70)) >> 4;
    bb_spr(SLOT_P2 + i, SPR_FRIEND, at[i],
           (i & 1 ? 156 : 151) - (hop > 0 ? hop : 0));
    bb_spr_color(SLOT_P2 + i, friend_ink[i]);
  }
  for (i = 0; i < 3; ++i, t += 21) {
    if (!(t & 63)) {
      x[i] = bb_rnd();
      y[i] = bb_rnd() & 63;
    }
    if ((t & 63) < 24) {
      bb_spr(SLOT_P2 + 4 + i, SPR_BOOM_1 + ((t & 63) >> 3), x[i] + 20, y[i]);
      bb_spr_color(SLOT_P2 + 4 + i, friend_ink[(y[i] + i) & 3]);
    } else {
      bb_spr_hide(SLOT_P2 + 4 + i);
    }
  }
  if (!state_t) bb_press_fire(10, BB_WHITE);
}

/* The stop's own set in flight, the fair's in the bonus round, and the shed's
 * hymn on the cards and at home. */
static void play_music(void) {
  bb_music(gstate == ST_CONTINUE || gstate == ST_GAMEOVER ? BB_STOP
           : gstate == ST_BONUS                           ? SONG_FAIR
           : gstate < ST_BONUS ? SONG_LAMPS + stop_idx(wave)
                               : SONG_SHED);
}

int main(void) {
  bb_init();
  make_ways();
  for (;;) {
    run_title();
    start_new_game();
    while (gstate != ST_TITLE) {
      bb_frame();
      if (score > best) best = score;
      play_music();
      if (gstate < ST_FRIEND) render_play();
      if (gstate == ST_PLAY || gstate == ST_BONUS) {
        do play();
        while ((gstate == ST_PLAY || gstate == ST_BONUS) && bb_again());
        continue;
      }
      if (state_t) --state_t;
      switch (gstate) {
      case ST_WAVE_CLEAR:
        if (!state_t) start_wave(wave + 1);
        break;
      case ST_STOP_INTRO:
        if (state_t) break;
        if (wave == 24)
          come_home();
        else
          start_bonus();
        break;
      case ST_BRIEF:
        if (state_t && (state_t > 150 || !bb_btnp(BB_FIRE))) break;
        init_tunnel();
        gstate = ST_PLAY;
        break;
      case ST_FRIEND: /* half way home it waits */
        if (wave == 12 ? bb_btnp(BB_FIRE) : !state_t) next_stop();
        break;
      case ST_CONTINUE:
        if (dead_t) --dead_t;
        bb_bnum(19, 13, (state_t + 49) / 50, 1);
        if (!dead_t && bb_btnp(BB_FIRE)) {
          refill();
          used_continue = 1;
          invuln_t = 100;
          start_wave(wave);
          init_tunnel();
        } else if (!state_t) {
          gstate = ST_GAMEOVER;
          state_t = 75;
          game_over();
        }
        break;
      case ST_GAMEOVER:
        if (!state_t && bb_btnp(BB_FIRE)) start_new_game();
        if (!state_t && bb_btnp(BB_LEFT | BB_RIGHT)) gstate = ST_TITLE;
        break;
      default:
        at_home();
        if (state_t || !bb_btnp(BB_FIRE)) break;
        bb_spr_size(SLOT_P1, 0, 0);
        bb_poke(0xd026, BB_CYAN);
        gstate = ST_TITLE;
      }
    }
  }
}
