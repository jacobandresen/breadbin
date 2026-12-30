/* Coast - OutRun-style summer road trip along an imaginary coast, with five
 * radio stations, 15 branching stages, traffic, damage, postcards and nitrous.
 *
 *   left/right  steer      up  gas      down  brake      fire  nitrous
 *
 * The road is `roads`: pictures of a straight road seen from five places across
 * it, wider than the screen and made of the edge tiles. Every
 * frame each of its 13 rows is copied only if it moved by a whole character or
 * its dashes changed; bb_split_x() moves the rows the pixels between. */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbgame.h"

/* Sprites, front to back */
#define SLOT_TRIM   0 /* tail lights and the passenger's hair */
#define SLOT_CABIN  1
#define SLOT_BODY   3
#define SLOT_THINGS 5 /* two cars, then a pickup or something by the road */
#define SLOT_SIDE   7

/* The road on the screen */
#define HORIZON    72 /* pixel line */
#define ROAD_ROW   9
#define ROWS       13
#define WIDTH      72 /* of a picture, its horizon point in the middle */
#define VIEWS      5
#define NEAR       100 /* our car's lines below the horizon */
#define ROAD_SPLIT 3

/* Tiles, in the TILES editor's order */
#define QUARTERS      (TILE_COIN + 2) /* quarter blocks, by their 4 bits */
#define TILE_EDGES    (TILE_LOGO + 1)
#define EDGE_SIDE     45 /* from a right edge to its left twin */
#define TILE_DASHES   (TILE_EDGES + 2 * EDGE_SIDE)
#define DASH_SIDE     20
#define TILE_SHOULDER 35 /* and the verge: # and $ are never written */

/* Game states */
#define STATE_TITLE   0
#define STATE_LIGHTS  1
#define STATE_DRIVE   2
#define STATE_TIMEUP  3
#define STATE_ARRIVED 4
#define STATE_WRECK   5
#define STATE_RESULTS 6

/* Speed is in 1/16 km/h: 290 km/h = 4640, 580 km/h = 9280 */
#define TOP_SPEED     4640
#define CLOSE_MIN_SPD 3200 /* 200 km/h */

/* Lateral position in 1/1024 lanes: lane 1 = -1024, lane 2 = 0, lane 3 = +1024 */
#define LANE_UNIT     1024
#define ROAD_HALF     1536 /* 1.5 lanes from centre */
#define SHOULDER_HALF 2048 /* 2.0 lanes from centre */
#define RAIL_X        1850 /* guardrail along water */
#define GRASS_X       2400 /* as far as the car can go on the grass */
#define SIDE_X        2900 /* trees and houses stand from here on */
#define SIDE_REACH    500  /* and are hit from this near */
#define CAR_HALF_W    512  /* 0.5 lanes */
#define CLOSE_MAX_DX  717  /* 0.5 + 0.2 lanes */
#define SIGN_HALF_W   200  /* fork divider sign */

/* Timers (50 Hz frames) */
#define LIGHTS_FRAMES 150 /* 3.0 s */
#define SPIN_FRAMES   75  /* 1.5 s */
#define NOCTRL_FRAMES 25  /* 0.5 s */
#define INVULN_FRAMES 100 /* 2.0 s */
#define SIGNAL_FRAMES 75  /* 1.5 s */
#define TIMEUP_FRAMES 200 /* 4.0 s */
#define ARRIVE_FRAMES 250 /* 5.0 s */
#define QM_METRES     402 /* quarter mile */
#define QM_LIMIT      375 /* 7.5 s */

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned char steering = 18;   /* its grip; more comes with speed */
unsigned char brakes = 46;     /* 16ths of a km/h a frame */
unsigned int nitro_time = 300; /* frames */

/* Traffic kinds and flags */
#define MAX_TRAF    5
#define TK_NONE     0
#define TK_SAME     1
#define TK_ONCOMING 2
#define TK_QUEEN    3

#define TF_PASSED   0x01
#define TF_WARN     0x02
#define TF_EDGE     0x04
#define TF_SIGNAL   0x08
#define TF_MOVING   0x10

/* Pickups */
#define MAX_PICKUP  2
#define PK_NONE     0
#define PK_BOTTLE   1
#define PK_POSTCARD 2

/* Water side flags */
#define WATER_LEFT  0x01
#define WATER_RIGHT 0x02

extern unsigned char bb_split_line[]; /* the runtime's */

static const char *const stations[5] = {
  "SEA BREEZE", "SUNNY SIDE", "COAST LINE", "SMOOTH FM ", "HIGH TIDE "};

/* How a stretch of road bends, by its row in the stage's chart */
static const signed char row_bend[7] = {5, 3, 2, 0, -2, -3, -5};

static const char *const endings[3] = {" TIME UP ", "TRIP DONE", " WRECKED "};
static const char *const lamps[4] = {"  GO!  ", "READY 1", "READY 2",
                                     "READY 3"};
/* The sky at the top and at the horizon, from morning to dusk */
static const unsigned char sky_high[5] = {BB_CYAN, BB_LIGHTBLUE, BB_CYAN,
                                          BB_ORANGE, BB_PURPLE};
static const unsigned char sky_low[5] = {BB_CYAN, BB_CYAN, BB_CYAN, BB_YELLOW,
                                         BB_PINK};
/* Metres ahead of the car at each row */
static const unsigned char row_m[ROWS] = {246, 75, 41, 26, 18, 13, 9,
                                          6,   4,  3,  1,  0,  0};
/* Big digits: 2 x 3 quarter blocks each */
static const unsigned char digits[60] = {
  7, 5, 5, 5, 3,  1, 14, 0, 10, 0, 3, 1, 3, 5, 7, 1, 3, 1, 3, 5,
  2, 5, 3, 1, 5,  5, 3,  5, 0,  1, 7, 1, 3, 5, 3, 1, 7, 1, 7, 5,
  3, 1, 3, 5, 10, 0, 2,  0, 7,  5, 7, 5, 3, 1, 7, 5, 3, 5, 3, 1};

/* The stages are painted in the rooms "stages 1 to 6" and so on, six to a room,
 * each in a block of 20 x 8 tiles:
 *
 *   SALTHAVEN      2  3   its name, and the stages the left and the right fork
 *                         lead to (none: this one ends at the goal)
 *                    304  its length, in 10 m
 *        /           458  the time it adds to the clock, in 1/10 s
 *    -      / -       60  how much traffic there is
 *   - / - \  \  \ -  110  how fast the slowest car is, in km/h
 *          \       / -160  and the fastest
 *          -         W    W: sea to the left, sea to the right, S between: sand
 *                    1 2  how far down the coast it is (the sky), its postcards
 *
 * The road is the - / \ (level, uphill, downhill), a stretch a column: in the
 * middle row it is straight, above it bends right, below it left. For a stage
 * more, paint its block and send a fork there. The room of the stage being
 * driven stays in BB_SPARE. */
#define BLOCK_W   20
#define BLOCK_H   8
#define NAME_W    12
#define STRETCHES 17 /* room for them in a block */
static const unsigned char *chart;
static unsigned int stage_len, stage_time; /* metres, frames */
static unsigned char stage_left, stage_right, stage_water, stage_sand;
static unsigned char stage_cars, stage_slow, stage_fast, stage_row,
  stage_postcards, stage_stretches;
static signed char stretch_bend;

/* Core game state */
static unsigned char station, state, stage, stages_driven, nitros, arrived_flag;
static unsigned char tyres_squeal, queen_spawned, queen_passed, qm_done;
static unsigned char free_road, bend_override_on;
static signed char bend_override, damage_side, cur_bend;
static unsigned char rail_cd, no_ctrl_t, invuln_t, spin_t, knocks;
static unsigned char close_streak, pc_spawned;
static unsigned char passes, postcards, time_bonus; /* for the trip's end */
static unsigned int clock_f, nitro_t, state_t, lights_t, qm_frames;
static unsigned int dist_rem, stage_m, next_traf_m, next_onc_m, next_bottle_m,
  next_pc_m;
static unsigned long dist_m, score, extra_score;
static unsigned int best;        /* in tens */
static int speed, car_x, damage; /* damage: 0..1000 */

/* Where we are on the stage's map */
static unsigned char stretch;
static unsigned int stretch_end;

/* Traffic cars */
static unsigned char t_on[MAX_TRAF], t_flags[MAX_TRAF], t_sig[MAX_TRAF];
static int t_z[MAX_TRAF], t_zrem[MAX_TRAF], t_x[MAX_TRAF], t_target_x[MAX_TRAF],
  t_spd[MAX_TRAF], t_cruise[MAX_TRAF], /* its speed when the road is free */
  t_want[MAX_TRAF];                    /* and with others ahead */
static unsigned int t_think[MAX_TRAF]; /* frames to its next lane change */
/* The better their AI, the sooner they weave. */
static unsigned int lane_rest(unsigned int frames_) {
  return frames_ * bb_by_ai(3, 2, 1) >> 1;
}

/* Road pickups */
static unsigned char pk_on[MAX_PICKUP];
static int pk_z[MAX_PICKUP], pk_zrem[MAX_PICKUP], pk_x[MAX_PICKUP];

/* A house or tree by the road */
static unsigned char side_img;
static int side_z, side_zrem, side_x;

/* How fast the car goes across, in 1/16 of its place a frame, and where a crash
 * puts it back. */
static int drift, back_x;

/* The road as drawn */
static unsigned char roads[2 * VIEWS - 1][ROWS * WIDTH];
#define LAST_ROAD BB_SPARE_2      /* and the last, there for want of memory */
static unsigned char shown[ROWS]; /* its place, and 32 for dashes */
static unsigned char land_l, land_r, land_at[ROWS]; /* columns of land_l */
static signed char shift[ROWS], view;
static int bend;
static unsigned char drawings; /* counts them: some things take turns */
static int across;             /* |car_x| */

static int away(int a, int b) {
  return a > b ? a - b : b - a;
}

/* The first tile of an edge or lane line that moves s pixels a line: far away,
 * and near. */
static const unsigned char edges[2][6] = {{0, 0, 2, 5, 9, 14},
                                          {0, 20, 23, 27, 32, 38}};
static const unsigned char dashes[2][4] = {{0, 1, 3, 6}, {10, 11, 13, 16}};

/* Put n tiles from t on into the row at `mid`, `by` right of it, or their
 * twins left of it. */
static unsigned char *mid;
static void lay(unsigned char t, unsigned char n, unsigned char by,
                unsigned char left) {
  unsigned char *p = mid;
  unsigned char k = n, tile = t;
  if (by >= WIDTH / 2) return; /* beyond the picture */
  if (by + k > WIDTH / 2) k = WIDTH / 2 - by;
  if (left) {
    p -= by;
    while (k--) *--p = tile++;
  } else {
    p += by;
    while (k--) *p++ = tile++;
  }
}

static void lay_dash(unsigned char r, signed char s) {
  unsigned char left = s < 0, n = left ? -s : s;
  lay(TILE_DASHES + (left ? DASH_SIDE : 0) + dashes[r > 2][n], n + 1, n * r,
      left);
}

/* The broad shoulder past an edge that moves s pixels a line, out to where the
 * rail is; its last columns are half land. */
static void lay_shoulder(unsigned char s, unsigned char r, unsigned char left) {
  unsigned char k = s * r + s, end = k + (r * 13 >> 3), tile;
  for (; k <= end && k < WIDTH / 2; ++k) {
    tile = k + (s >> 1) < end ? TILE_SHOULDER : TILE_SHOULDER + 1;
    if (left)
      *(mid - 1 - k) = tile;
    else
      mid[k] = tile;
  }
}

/* Draw row n / 2 of the pictures: for an odd n without its lane lines, then for
 * an even n the copy with them. */
static void make_row(unsigned char n) {
  unsigned char v = (n >> 1) / ROWS, r = (n >> 1) % ROWS, near_us = r > 2,
                *row = roads[2 * v] + r * WIDTH, s = 5 - v, a, b;
  mid = row + WIDTH / 2;
  if (n & 1) {
    memset(row, TILE_LAND, WIDTH);
    lay_shoulder(s, r, 0);
    lay(TILE_EDGES + edges[near_us][s], s + 1 + near_us, s * r, 0);
    s = v + 1;
    lay_shoulder(s, r, 1);
    lay(TILE_EDGES + EDGE_SIDE + edges[near_us][s], s + 1 + near_us, s * r, 1);
    a = s * r; /* the road, as much as the picture has room for */
    b = 6 * r - a;
    if (a > WIDTH / 2) a = WIDTH / 2;
    if (b > WIDTH / 2) b = WIDTH / 2;
    memset(mid - a, 32, a + b);
    return;
  }
  mid = (v < VIEWS - 1 ? roads[2 * v + 1] : LAST_ROAD) + r * WIDTH;
  memcpy(mid, row, WIDTH);
  mid += WIDTH / 2;
  if (!r) return;
  lay_dash(r, 3 - v);
  lay_dash(r, 1 - v);
}

/* Where each row begins on the screen, and in the pictures of a view */
static const unsigned int row_at[ROWS] = {360, 400, 440, 480, 520, 560, 600,
                                          640, 680, 720, 760, 800, 840};
static const unsigned int pic_at[ROWS] = {32,  104, 176, 248, 320, 392, 464,
                                          536, 608, 680, 752, 824, 896};

/* Move the road to where the car is and the bend goes. */
static void draw_road(void) {
  unsigned char r = ROWS, x, end, m = (unsigned char)dist_m, last = 7, *c;
  unsigned int row;
  static unsigned char *pics = roads[4], *dashed = roads[5]; /* of this view */
  static int seen_x, step, start, start_6; /* the rest are for this car_x */
  int cam, at, d;
  signed char v = view;
  if (car_x != seen_x) {
    seen_x = car_x;
    at = seen_x >> 2; /* a third of it, near enough */
    cam = at + (at >> 2);
    cam += cam >> 4;
    v = cam < -384 ? -2 : cam > 384 ? 2 : (signed char)((cam + 128) >> 8);
    if (v != view) {
      view = v;
      pics = roads[2 * v + 4];
      dashed = v < 2 ? pics + ROWS * WIDTH : LAST_ROAD;
      memset(shown, 255, sizeof shown);
    }
    cam -= v * 256;
    step = cam * 8;
    start = -cam * NEAR;
    start_6 = start + step * 6;
  }
  at = cur_bend * 64;
  if (at != bend) { /* an eighth of the way there, */
    at -= bend;
    bend += at < 0 ? -(-at >> 3) : at >> 3; /* towards 0 */
  }
  at = start;
  d = step;
  if (!(drawings & 1)) { /* half the road each time: on from the sixth row */
    r = 7;
    last = 0;
    at = start_6;
    if (bend) {
      d += bend * 6;
      at += bend * 21;
    }
  }
  while (r > last) {
    --r;
    x = at >> 8;
    d += bend;
    at += d;
    if (x != (unsigned char)shift[r]) {
      shift[r] = (signed char)x;
      bb_split_x(ROAD_SPLIT + r, x & 7);
    }
    x = (unsigned char)(x ^ 128) >> 3; /* 16: in the middle */
    if ((unsigned char)(m + row_m[r]) & 8) x |= 32;
    if (x != shown[r]) {
      shown[r] = x;
      row = row_at[r];
      c = pics;
      if (x & 32) {
        c = dashed;
        x &= 31;
      }
      memcpy(BB_SCREEN + row, c + pic_at[r] - x, 40);
      x += 4;
      c = BB_COLOR + row;
      end = land_at[r];
      land_at[r] = x;
      while (end < x) c[end++] = land_l;
      while (end > x) c[--end] = land_r;
    }
  }
}

/* How far below the horizon things at each metre are. */
#define LINES_AT 141
static unsigned char lines_at[LINES_AT];

/* Show one of the pictures from `img` on at distance z (1/4 m), lane place x.
 * What stands on the land is put a little further out: the shoulder's edge goes
 * in steps of a tile, and nothing is to stand on it. It is twice a car's size,
 * too. */
static void draw_thing(unsigned char slot, unsigned char img, int z, int x) {
  unsigned char lines = lines_at[z >> 2], size = lines, big;
  int out = 0;
  if (away(x, 0) > SHOULDER_HALF) {
    out = x >> 6;
    size <<= 1;
  }
  x = out + 148 + shift[lines >> 3] + (((x >> 4) - view * 32) * lines >> 5);
  big = size >= 36;
  if (big) {
    x -= 12;
    lines -= 21;
  }
  if (x < -48 || x > 319) return;
  bb_spr_size(slot, big, big);
  img += size < 12                         ? 0
         : size < 18                       ? 1
         : size < 26 || (big && size < 52) ? 2
                                           : 3;
  bb_spr(slot, img, x, HORIZON - 21 + lines);
}

#define NONE 255
static void draw_car(unsigned char slot, unsigned char i) {
  static const unsigned char paints[4] = {BB_PINK, BB_LIGHTGREEN, BB_ORANGE,
                                          BB_PURPLE};
  unsigned char kind = t_on[i];
  draw_thing(slot,
             kind == TK_QUEEN      ? SPR_TRUCK_8
             : kind == TK_ONCOMING ? SPR_VAN_8
                                   : SPR_HATCH_8,
             t_z[i], t_x[i]);
  if (bb_frames & 4 && t_flags[i] & (TF_WARN | TF_SIGNAL))
    bb_spr_color(slot, BB_YELLOW);
  else if (kind != TK_QUEEN)
    bb_spr_color(slot, paints[i & 3]);
}

static void draw_sprites(void) {
  static unsigned char next;
  unsigned char i, n, first = NONE, blink = bb_frames & 4;
  int x = 112 + (car_x >> 4), y = 134 + (nitro_t ? blink >> 2 : 0);
  if (spin_t) x += blink ? 8 : -8;
  if (x < -24) x = -24;
  bb_spr(SLOT_BODY, SPR_BODY, x, y);
  bb_spr(SLOT_BODY + 1, SPR_BODY_R, x + 48, y);
  bb_spr(SLOT_TRIM, SPR_TRIM, x + 24, y - 16);
  if (bb_btn(BB_DOWN)) bb_spr_color(SLOT_TRIM, BB_PINK);
  if (nitro_t && blink) bb_spr_color(SLOT_TRIM, BB_YELLOW);
  if (bb_btn(BB_LEFT)) --x;
  if (bb_btn(BB_RIGHT)) ++x;
  bb_spr(SLOT_CABIN, SPR_CABIN, x + 24, y - 18);
  bb_spr(SLOT_CABIN + 1, SPR_CABIN_R, x + 48, y - 18);

  bb_spr_hide(SLOT_THINGS);
  bb_spr_hide(SLOT_THINGS + 1);
  /* The nearest car has a sprite, the others take turns at the next */
  for (i = 0; i < MAX_TRAF; ++i)
    if (t_on[i] != TK_NONE && t_z[i] >= 0 && t_z[i] <= 560 &&
        (first == NONE || t_z[i] < t_z[first]))
      first = i;
  if (first != NONE) {
    draw_car(SLOT_THINGS, first);
    for (n = MAX_TRAF; n; --n) {
      if (++next >= MAX_TRAF) next = 0;
      if (next == first || t_on[next] == TK_NONE || t_z[next] < 0 ||
          t_z[next] > 560)
        continue;
      draw_car(SLOT_THINGS + 1, next);
      break;
    }
  }
  if (drawings & 1) return;
  bb_spr_hide(SLOT_SIDE);
  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] == PK_NONE || pk_z[i] < 0) continue;
    draw_thing(SLOT_SIDE, pk_on[i] == PK_BOTTLE ? SPR_BOTTLE_8 : SPR_CARD_8,
               pk_z[i], pk_x[i]);
    return;
  }
  if (side_z > 0) draw_thing(SLOT_SIDE, side_img, side_z, side_x);
}

/* The big digit at each column, and its colour. */
static unsigned char lit[21];

static void put_digit(unsigned char x, unsigned char y, unsigned char n,
                      unsigned char color) {
  const unsigned char *d;
  unsigned int at;
  unsigned char i = n | color << 4, *s, *c;
  if (i == lit[x]) return;
  lit[x] = i;
  d = digits + n * 6;
  at = y * 40 + x;
  s = BB_SCREEN + at;
  c = BB_COLOR + at;
  for (i = 0; i < 81; i += 40) {
    s[i] = QUARTERS + *d++;
    s[i + 1] = QUARTERS + *d++;
    c[i] = c[i + 1] = color;
  }
}

/* One part of the panel each frame. */
static const char *nitro_word; /* what the passenger thinks of the nitrous */
static const char *said;       /* what the panel says, new or not */
static unsigned int call_from; /* and since when, if it calls something out */

static void hud_tick(void) {
  static unsigned char part;
  const char *s;
  unsigned char i, n = 0;
  unsigned int v;
  switch (++part & 7) {
  case 0:
    i = (clock_f + 49) / 50;
    if (i > 99) i = 99;
    put_digit(17, 2, i / 10, i < 10 ? BB_RED : BB_YELLOW);
    put_digit(20, 2, i % 10, i < 10 ? BB_RED : BB_YELLOW);
    break;
  case 1:
  case 5:
    for (v = speed >> 4; v >= 100; v -= 100) ++n;
    i = (unsigned char)v;
    put_digit(1, 22, n, BB_WHITE);
    put_digit(4, 22, i / 10, BB_WHITE);
    put_digit(7, 22, i % 10, BB_WHITE);
    break;
  case 2:
    bb_score(3, 0, (unsigned int)(score / 10), 1, BB_WHITE);
    break;
  case 3:
    v = (stage_len - stage_m) / 100;
    bb_num(33, 1, v / 10, 1, BB_WHITE);
    bb_num(35, 1, v % 10, 1, BB_WHITE);
    break;
  case 4:
    if (!said && bb_frames - call_from < 50) break;
    s = nitro_t                                    ? nitro_word
        : tyres_squeal                             ? "  TYRES SQUEAL    "
        : stage_left && stage_m >= stage_len - 200 ? "< EASY FORK HARD >"
                                                   : "                  ";
    if (s != said) bb_text(21, 24, s, BB_YELLOW);
    said = s;
    break;
  case 6:
    put_digit(14, 22, speed < 4000 ? 1 + speed / 1000 : 5, BB_YELLOW);
    for (i = 0; i < 3; ++i)
      bb_set_tile_col(17 + i, 23, TILE_BOTTLE,
                      i < nitros ? BB_CYAN : BB_DARKGREY);
    n = damage / 100;
    for (i = 0; i < 10; ++i)
      bb_set_tile_col(29 + i, 23, 45, i < n ? BB_RED : BB_DARKGREY);
  }
}

static void add_extra(unsigned long pts) {
  extra_score += pts;
  score += pts;
}

/* Points called out where the hints are, for a second. */
static void call_out(const char *what, unsigned int pts) {
  unsigned char at = 22;
  add_extra(pts);
  bb_text(21, 24, "                  ", BB_YELLOW);
  bb_text(at, 24, what, BB_WHITE);
  while (*what++) ++at;
  bb_set_tile_col(at, 24, '+', BB_YELLOW);
  bb_score(at + 1, 24, pts / 10, 1, BB_YELLOW);
  said = 0;
  call_from = bb_frames;
}

static void clear_traffic(void) {
  memset(t_on, TK_NONE, sizeof t_on);
  memset(t_flags, 0, sizeof t_flags);
  memset(pk_on, PK_NONE, sizeof pk_on);
}

/* The number in the three tiles at p, spaces for zeros. */
static unsigned int number(const unsigned char *p) {
  return ((p[0] & 15) * 10 + (p[1] & 15)) * 10 + (p[2] & 15);
}

/* The row the road is in at a stretch, 0 to 6 (7: the road ends before it) */
static unsigned char chart_row(unsigned char at) {
  const unsigned char *p = chart + 40 + at;
  unsigned char r = 0;
  while (r < 7 && *p == ' ') {
    p += 40;
    ++r;
  }
  return r;
}

/* Read what is painted of stage `stage`. */
static void read_stage(void) {
  const unsigned char *p;
  unsigned char i;
  bb_room_get(ROOM_STAGES_1_TO_6 + stage / 6, BB_SPARE);
  p = BB_SPARE + stage % 6 / 2 * (40 * BLOCK_H);
  if (stage & 1) p += BLOCK_W;
  chart = p;
  stage_left = number(p + 13);
  stage_right = number(p + 16);
  p += 40 + STRETCHES;
  stage_len = number(p) * 10;
  stage_time = number(p + 40) * 5;
  stage_cars = number(p + 80);
  stage_slow = number(p + 120);
  stage_fast = number(p + 160);
  stage_water = 0;
  if (p[200] != ' ') stage_water = WATER_LEFT;
  if (p[202] != ' ') stage_water |= WATER_RIGHT;
  stage_sand = p[201] != ' ';
  stage_row = p[240] & 15;
  stage_postcards = p[242] & 15;
  i = 0;
  while (i < STRETCHES && chart_row(i) < 7) ++i;
  stage_stretches = i;
  stretch_bend = row_bend[chart_row(0)];
}

static void setup_stage(unsigned char st_idx) {
  unsigned char i, *c = BB_COLOR + 40 * (ROAD_ROW - 1), land;
  stage = st_idx;
  read_stage();
  land = 8 + (stage_sand ? BB_YELLOW : BB_GREEN);
  stage_m = 0;
  side_z = 0;
  pc_spawned = 0;
  stretch = 0;
  stretch_end = stage_len / stage_stretches;
  next_pc_m = stage_len / (stage_postcards + 1);
  next_traf_m = 120;
  next_onc_m = 200;
  next_bottle_m = 900;
  land_l = stage_water & WATER_LEFT ? 8 + BB_BLUE : land;
  land_r = stage_water & WATER_RIGHT ? 8 + BB_BLUE : land;
  for (i = 0; i < 40; ++i)
    if ((c[i] & 7) > 4) c[i] = (c[i] & 8) | ((i < 20 ? land_l : land_r) & 7);
  memset(c + 40, land_r, 40 * ROWS);
  memset(shown, 255, sizeof shown);
  memset(shift, 0, sizeof shift);
  memset(land_at, 0, sizeof land_at);

  i = stage_row - 1;
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, sky_high[i], BB_BLACK, BB_LIGHTGREY, BB_WHITE);
  bb_split(2, 6, sky_low[i], BB_BLACK);
  for (i = 0; i < ROWS; ++i)
    bb_split(ROAD_SPLIT + i, ROAD_ROW + i, BB_GREY, BB_BLACK);
  bb_split_text(ROAD_SPLIT + ROWS, ROAD_ROW + ROWS, BB_BLACK, BB_BLACK);
  --bb_split_line[ROAD_SPLIT + ROWS]; /* sooner: the car's sprites delay it */
  for (i = 0; i <= ROAD_SPLIT + ROWS; ++i) bb_split_x(i, 0);
  bb_splits_on(ROAD_SPLIT + ROWS + 1);
  if (state == STATE_TITLE) return;
  bb_num(36, 0, stage_row, 1, BB_WHITE);
  memcpy(BB_SCREEN + 41, chart, NAME_W);
  bb_text(28, 1, stage_left ? "FORK  .  KM" : "GOAL  .  KM", BB_WHITE);
}

/* A new trip at the start of stage 1, in `new_state`. */
static void start_trip(unsigned char new_state) {
  state = new_state;
  bb_spr_all_hide();
  bb_room(state == STATE_TITLE ? ROOM_TITLE : ROOM_DRIVE);
  bb_spr_size(SLOT_TRIM, 1, 1);
  bb_spr_size(SLOT_CABIN, 0, 0);
  bb_spr_size(SLOT_CABIN + 1, 0, 0);
  bb_spr_size(SLOT_BODY, 1, 1);
  bb_spr_size(SLOT_BODY + 1, 1, 1);
  setup_stage(0);
  clear_traffic();
  clock_f = stage_time;
  nitros = 1;
  damage_side = 1;
  lights_t = LIGHTS_FRAMES;
  speed = car_x = drift = damage = bend = 0;
  stages_driven = arrived_flag = tyres_squeal = queen_spawned = queen_passed =
    qm_done = free_road = bend_override_on = rail_cd = no_ctrl_t = invuln_t =
      spin_t = knocks = close_streak = passes = postcards = time_bonus = 0;
  cur_bend = bend_override = 0;
  nitro_t = state_t = qm_frames = dist_rem = 0;
  dist_m = score = extra_score = 0;
  if (state == STATE_TITLE) return;
  memset(lit, 0, sizeof lit);
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_text(30, 0, "STAGE  /5", BB_LIGHTGREY);
  bb_num(36, 0, 1, 1, BB_WHITE);
  bb_text(17, 1, "TIME", BB_YELLOW);
  bb_text(10, 24, "KMH", BB_LIGHTGREY);
  bb_text(17, 22, "N2O", BB_CYAN);
  bb_text(31, 22, "DAMAGE", BB_LIGHTGREY);
  said = 0;
}

/* Take damage; true if that wrecks the car. */
static unsigned char hurt(int add, signed char side) {
  bb_sfx(SFX_BUMP);
  damage += add;
  damage_side = side;
  if (damage < 1000) return 0;
  damage = 1000;
  speed = 0;
  nitro_t = 0;
  spin_t = 0;
  state = STATE_WRECK;
  state_t = TIMEUP_FRAMES;
  return 1;
}

static void crash_car(signed char side) {
  close_streak = 0;
  nitro_t = 0;
  if (hurt(150 + (int)(((long)300 * speed) / TOP_SPEED), side)) return;
  spin_t = SPIN_FRAMES;
  speed = drift = 0;
  invuln_t = SPIN_FRAMES + INVULN_FRAMES;
  back_x = car_x > ROAD_HALF ? LANE_UNIT : 0; /* never into the oncoming lane */
}

static int effective_top_speed(void) {
  int top = damage ? TOP_SPEED - damage * 29 / 25 : TOP_SPEED;
  if (nitro_t) top <<= 1;
  if (across > SHOULDER_HALF) return top * 3 / 10;
  if (across > ROAD_HALF) return top * 3 / 5;
  return top;
}

static void update_road_bend(void) {
  if (bend_override_on) {
    cur_bend = bend_override;
  } else if (free_road) {
    cur_bend = 0;
  } else {
    while (stage_m >= stretch_end && stretch < stage_stretches - 1) {
      ++stretch;
      stretch_end = (unsigned int)((unsigned long)stage_len * (stretch + 1) /
                                   stage_stretches);
      stretch_bend = row_bend[chart_row(stretch)];
    }
    cur_bend = stretch_bend;
  }
}

static void spawn_traffic_car(unsigned char kind, int z_q, int x_pos,
                              int spd16) {
  unsigned char i;
  for (i = 0; i < MAX_TRAF; ++i) {
    if (t_on[i] != TK_NONE) continue;
    t_on[i] = kind;
    t_z[i] = z_q;
    t_x[i] = t_target_x[i] = x_pos;
    t_spd[i] = t_cruise[i] = t_want[i] = spd16;
    t_think[i] = lane_rest(60 + bb_rnd());
    t_zrem[i] = 0;
    t_flags[i] = t_sig[i] = 0;
    return;
  }
}

static void spawn_pickup(unsigned char kind, int z_q, int x_pos) {
  unsigned char i;
  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] != PK_NONE) continue;
    pk_on[i] = kind;
    pk_z[i] = z_q;
    pk_zrem[i] = 0;
    pk_x[i] = x_pos;
    return;
  }
}

/* As fast as the cars are on this stage. */
static unsigned int some_speed(void) {
  unsigned char lo = stage_slow;
  return (lo + ((unsigned int)bb_rnd() * (stage_fast - lo) >> 8)) << 4;
}

/* One of the two lanes that go our way */
static int some_lane(void) {
  return bb_rnd() & 1 ? 0 : LANE_UNIT;
}

static void update_spawning(void) {
  if (free_road) return;

  /* The queen of the road, once per trip from the second stage on */
  if (!queen_spawned && stages_driven >= 1 && stage_m >= 600) {
    queen_spawned = 1;
    next_traf_m = next_onc_m = stage_m + 200;
    /* (behind the others that came: at 560 the queen came inside one) */
    spawn_traffic_car(TK_QUEEN, 640, LANE_UNIT, 140 << 4);
  }

  /* Postcards evenly spaced across the stage */
  if (pc_spawned < stage_postcards && stage_m >= next_pc_m) {
    ++pc_spawned;
    next_pc_m += stage_len / (stage_postcards + 1);
    spawn_pickup(PK_POSTCARD, 520, some_lane());
  }

  if (stage_m >= next_bottle_m && stage_m < stage_len - 300) {
    next_bottle_m = stage_m + 1400;
    spawn_pickup(PK_BOTTLE, 520, some_lane());
  }

  if (stage_m >= stage_len - 250) return;
  /* Of all cars one meets, most come the other way */
  if (stage_m >= next_traf_m) {
    next_traf_m = stage_m + 18000U / stage_cars + (bb_rnd() >> 2);
    spawn_traffic_car(TK_SAME, 600, some_lane(), some_speed());
  }
  if (stage_m >= next_onc_m) {
    next_onc_m = stage_m + 7000U / stage_cars + (bb_rnd() >> 2);
    spawn_traffic_car(TK_ONCOMING, 600, -LANE_UNIT, some_speed());
  }
}

/* Move something by `v` (1/16 km/h) for a frame: quarter metres, the rest in
 * *rem. */
static signed char quarters(int *rem, int v) {
  signed char n = 0;
  v += *rem;
  while (v >= 2880) { /* the quick way first */
    v -= 2880;
    n += 4;
  }
  while (v <= -2880) {
    v += 2880;
    n -= 4;
  }
  while (v >= 720) {
    v -= 720;
    ++n;
  }
  while (v <= -720) {
    v += 720;
    --n;
  }
  *rem = v;
  return n;
}

/* May car i go to the lane at `to`? No one is beside it there, nor soon. */
static unsigned char lane_free(unsigned char i, int to) {
  unsigned char j;
  int z = t_z[i];
  for (j = 0; j < MAX_TRAF; ++j)
    if (j != i && t_on[j] != TK_NONE && away(t_x[j], to) < CAR_HALF_W &&
        away(t_z[j], z) < 40)
      return 0;
  if (away(car_x, to) >= CAR_HALF_W || z < -48) return 1;
  return z > 48 + (speed > t_spd[i] ? (speed - t_spd[i]) / 9 : 0);
}

/* A car going our way: it brakes for what is close ahead, and changes lanes now and then. */
static void drive_car(unsigned char i) {
  unsigned char j;
  int z = t_z[i], x = t_x[i], want, gap;
  /* It looks around every eighth step */
  if (!((clock_f ^ i) & 7)) {
    want = t_cruise[i];
    for (j = 0; j < MAX_TRAF; ++j) {
      if (j == i || t_on[j] == TK_NONE || t_on[j] == TK_ONCOMING) continue;
      gap = t_z[j] - z;
      if (gap > 0 && gap < 40 && t_spd[j] < want &&
          /* (one that signals is let in) */
          (away(t_x[j], x) < 410 || away(t_target_x[j], x) < 410))
        want = t_spd[j];
    }
    if (z < 0 && z > -40 && speed < want && away(car_x, x) < 460) want = speed;
    t_want[i] = want;
  }
  gap = t_want[i] - t_spd[i];
  if (gap) t_spd[i] += gap > 28 ? 28 : gap < -93 ? -93 : gap;

  if (t_flags[i] & TF_SIGNAL) {
    if (t_sig[i])
      --t_sig[i];
    else if (!(t_flags[i] & TF_MOVING) && lane_free(i, t_target_x[i]))
      t_flags[i] |= TF_MOVING;
  } else if (!--t_think[i]) {
    t_think[i] = lane_rest(125);
    gap = x > CAR_HALF_W ? 0 : LANE_UNIT;
    /* CHILL drivers only get out of our way, WICKED ones only into it */
    if (free_road || !lane_free(i, gap) ||
        (bb_ai_level != 1 &&
         (away(car_x, x) < CAR_HALF_W) == (bb_ai_level >> 1)))
      return;
    t_target_x[i] = gap;
    t_flags[i] |= TF_SIGNAL;
    t_sig[i] = SIGNAL_FRAMES;
  }
  if (!(t_flags[i] & TF_MOVING)) return;
  gap = t_target_x[i] - x;
  if (gap > 24) {
    x += 24;
  } else if (gap < -24) {
    x -= 24;
  } else {
    x += gap;
    t_flags[i] &= (unsigned char)~(TF_SIGNAL | TF_MOVING);
    t_think[i] = lane_rest(150 + bb_rnd());
  }
  t_x[i] = x;
}

static void update_car(unsigned char i) {
  unsigned char kind = t_on[i];
  int z = t_z[i], x, spd, dx;
  if (kind == TK_SAME) drive_car(i);
  x = t_x[i];
  spd = t_spd[i];

  /* Oncoming drivers warn, brake and edge over if we are in their lane */
  if (kind == TK_ONCOMING && z > 0 && z < 300 && car_x < -128) {
    if (!(t_flags[i] & TF_WARN)) bb_sfx(SFX_HORN);
    t_flags[i] |= TF_WARN | TF_EDGE;
    if (spd > (40 << 4)) t_spd[i] = spd -= 32;
    if (x > -1400) x -= 12;
  }

  z += quarters(&t_zrem[i], (kind == TK_ONCOMING ? -spd : spd) - speed);
  t_z[i] = z;
  t_x[i] = x;
  dx = away(car_x, x);

  if (away(z, 0) <= 16 && dx < CAR_HALF_W && !invuln_t && !spin_t &&
      state == STATE_DRIVE) {
    if (kind == TK_ONCOMING) {
      t_on[i] = TK_NONE;
      crash_car(car_x < x ? 1 : -1);
      return;
    }
    dx = speed > spd ? speed - spd : 0;
    spd -= spd >> 2;
    if (speed > spd) speed = spd;
    drift = car_x < x ? -1300 : 1300; /* pushed aside */
    no_ctrl_t = NOCTRL_FRAMES;
    invuln_t = INVULN_FRAMES;
    close_streak = 0;
    ++knocks;
    nitro_t = 0;
    if (z < 0) { /* it ran into us: it stays behind */
      t_z[i] = -24;
      t_spd[i] = speed;
    } else {
      t_z[i] = 24;
    }
    hurt(90 + (int)(((long)300 * dx) / TOP_SPEED), car_x < x ? 1 : -1);
    return;
  }

  if (z < -16 && !(t_flags[i] & TF_PASSED)) {
    t_flags[i] |= TF_PASSED;
    if (kind == TK_QUEEN) queen_passed = 1;
    if (state == STATE_DRIVE && !spin_t && speed >= CLOSE_MIN_SPD &&
        dx >= CAR_HALF_W && dx < CLOSE_MAX_DX) {
      call_out(kind == TK_QUEEN ? "BY AN INCH! "
               : bb_rnd() < 90  ? "EEK! "
                                : "CLOSE ",
               (close_streak < 12 ? 1 + close_streak / 3 : 5) * 300U);
      ++close_streak;
      ++passes;
      bb_sfx(SFX_BOOST);
    }
  }
  if (z < -120 || z > 960) t_on[i] = TK_NONE;
}

static void update_traffic_and_pickups(void) {
  unsigned char i;
  for (i = 0; i < MAX_TRAF; ++i)
    if (t_on[i] != TK_NONE) update_car(i);

  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] == PK_NONE) continue;
    pk_z[i] += quarters(&pk_zrem[i], -speed);
    if (state == STATE_DRIVE && !spin_t && pk_z[i] >= -16 && pk_z[i] <= 16 &&
        away(car_x, pk_x[i]) < CAR_HALF_W) {
      if (pk_on[i] == PK_POSTCARD || nitros < 3) {
        if (pk_on[i] == PK_POSTCARD) {
          call_out("POSTCARD ", 2000);
          ++postcards;
        } else {
          call_out("NITROUS ", 500);
          ++nitros;
        }
        bb_sfx(SFX_BOOST);
      }
      pk_on[i] = PK_NONE;
    } else if (pk_z[i] < -80) {
      pk_on[i] = PK_NONE;
    }
  }

  side_z += quarters(&side_zrem, -speed);
  if (side_z > 0) {
    if (side_z <= 16 && state == STATE_DRIVE && !invuln_t &&
        away(car_x, side_x) < SIDE_REACH)
      crash_car(car_x < 0 ? -1 : 1);
  } else {
    /* the next one: before a car that is off the road, else on either side */
    i = bb_rnd() & 1;
    side_x = SIDE_X;
    if (across > ROAD_HALF) {
      i = car_x > 0;
      side_x = GRASS_X;
    }
    if (stage_water == WATER_LEFT) i = 1;
    if (stage_water == WATER_RIGHT) i = 0;
    side_x += bb_rnd();
    if (!i) side_x = -side_x;
    side_z = 400;
    side_img = !(bb_frames & 2) ? SPR_TREE_8
               : side_x < 0     ? SPR_HOUSE_L_8
                                : SPR_HOUSE_8;
    if (stage_water == (WATER_LEFT | WATER_RIGHT)) side_z = 0;
  }
}

/* The end of a stage: the goal, the sign between the roads, or a fork. */
static void end_stage(void) {
  unsigned char next_st = car_x < 0 ? stage_left : stage_right;
  if (!next_st) {
    ++stages_driven;
    arrived_flag = 1;
    time_bonus = (clock_f + 49) / 50;
    add_extra(time_bonus * 1000UL);
    nitro_t = 0;
    state = STATE_ARRIVED;
    state_t = ARRIVE_FRAMES;
  } else if (across < SIGN_HALF_W) {
    stage_m = stage_len - 20;
    crash_car(car_x < 0 ? -1 : 1);
    return;
  } else {
    ++stages_driven;
    call_out("CHECKPOINT ", stage_row * 10000U);
    damage = damage > 300 ? damage - 300 : 0;
    clear_traffic();
    setup_stage(next_st - 1);
    clock_f += stage_time;
  }
  bb_sfx(SFX_BOOST);
}

/* Steering, the push outward in bends and the pull of damage. The car takes a
 * moment to go where it is asked, and longer when its tyres slide. */
static void steer(void) {
  static unsigned char at_speed; /* what the next ones are for */
  static signed char at_bend;
  static int turn, push, pull, at_damage, want;
  unsigned char v;
  unsigned int force;
  tyres_squeal = 0;
  if (!speed) {
    drift = 0;
    return;
  }
  v = speed >> 6;
  if (v != at_speed || cur_bend != at_bend || damage != at_damage) {
    at_speed = v;
    at_damage = damage;
    pull = (int)(((unsigned int)(damage >> 2) * v + 697) / 1394);
    at_bend = cur_bend;
    turn = steering + (v * 15 >> 5);
    force = v * 113U >> 6; /* 128 at the top speed */
    if (force > 255) force = 255;
    push = cur_bend * (int)(force * force >> 7);
    push = (push * 13 + (push >> 2) + (cur_bend > 0 ? 64 : 0)) >> 7;
  }
  want = -push;
  if (!no_ctrl_t) {
    if (bb_btn(BB_LEFT)) want -= turn;
    if (bb_btn(BB_RIGHT)) want += turn;
  }
  if (push > turn || -push > turn) {
    tyres_squeal = 1;
    if (speed > 12) speed -= 12;
  }
  if (damage_side < 0)
    want -= pull;
  else if (damage_side)
    want += pull;
  want = (want << 4) - drift;
  drift += tyres_squeal ? want / 16 : want / 4;
  car_x += (drift + 8) >> 4;
}

/* A number of one or two digits that ends in column cx */
static void amount(unsigned char cx, unsigned char y, unsigned char n,
                   unsigned char ink) {
  bb_small(n > 9 ? cx - 1 : cx, y, n, ink);
}

/* The same with a tenth after it, and its unit. */
static void tenths(unsigned char cx, unsigned char y, unsigned int n,
                   const char *unit, unsigned char ink) {
  amount(cx, y, n / 10, ink);
  bb_text(cx + 1, y, ".", ink);
  bb_num(cx + 2, y, n % 10, 1, ink);
  bb_text(cx + 4, y, unit, ink);
}

/* The trip's end: how far it went, and what it paid. */
static void results(void) {
  static const char *const lines[6] = {"DISTANCE",     "STAGES",
                                       "QUARTER MILE", "CLOSE PASSES",
                                       "POSTCARDS",    "SECONDS LEFT"};
  unsigned char i;
  bb_spr_all_hide();
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_x(0, 0);
  bb_splits_on(1);
  bb_cls(32, BB_WHITE);
  bb_text(15, 2, endings[state - STATE_TIMEUP],
          state == STATE_ARRIVED ? BB_YELLOW : BB_RED);
  bb_text(7, 4, state == STATE_ARRIVED ? "YOU REACHED" : "YOU STOPPED IN",
          BB_LIGHTGREY);
  memcpy(BB_SCREEN + (state == STATE_ARRIVED ? 179 : 182), chart, NAME_W);
  for (i = 0; i < 6; ++i) bb_text(7, 7 + i * 2, lines[i], BB_CYAN);
  tenths(28, 7, dist_m / 100, "KM", BB_WHITE);
  amount(28, 9, state == STATE_ARRIVED ? 5 : stages_driven + 1, BB_WHITE);
  if (qm_done)
    tenths(28, 11, qm_frames / 5, "S", BB_WHITE);
  else
    bb_text(28, 11, "-", BB_WHITE);
  amount(28, 13, passes, BB_WHITE);
  amount(28, 15, postcards, BB_WHITE);
  amount(28, 17, time_bonus, BB_WHITE);
  bb_text(13, 19, "SCORE", BB_YELLOW);
  bb_score(19, 19, (unsigned int)(score / 10), 1, BB_WHITE);
  best = bb_best(15, 21, (unsigned int)(score / 10), best);
  bb_text(15, 23, "PRESS FIRE", BB_WHITE);
}

static void step_driving(void) {
  int top, dv;
  signed char side;
  unsigned char ink;

  if (rail_cd) --rail_cd;
  if (no_ctrl_t) --no_ctrl_t;
  if (invuln_t) --invuln_t;

  if (state == STATE_LIGHTS) {
    if (lights_t) --lights_t;
    if (lights_t < LINES_AT)
      lines_at[lights_t] = 41 * NEAR / (lights_t * 4 + 41);
    if (lights_t < 2 * VIEWS * ROWS) make_row((unsigned char)lights_t);
    if (!lights_t) state = STATE_DRIVE;
    bb_text(16, 6, lamps[(lights_t + 49) / 50], BB_YELLOW);
    return;
  }

  /* Time up, arrived or wrecked: roll to a stop */
  if (state != STATE_DRIVE) {
    speed = speed > 20 ? speed - 20 : 0;
    if (state_t) --state_t;
    if (!state_t) {
      bb_music(BB_STOP);
      results();
      state = STATE_RESULTS;
    }
    return;
  }

  if (!qm_done) ++qm_frames;
  if (clock_f) --clock_f;
  if (!clock_f) {
    nitro_t = 0;
    state = STATE_TIMEUP;
    state_t = TIMEUP_FRAMES;
    return;
  }

  if (spin_t) {
    speed = 0;
    tyres_squeal = 0;
    car_x += (back_x - car_x) >> 4; /* it slides back to the road */
    if (!--spin_t) car_x = back_x;
    update_traffic_and_pickups();
    return;
  }

  if (nitro_t) --nitro_t;
  if (nitros && !nitro_t && !no_ctrl_t && bb_btnp(BB_FIRE)) {
    --nitros;
    nitro_t = nitro_time;
    nitro_word = speed < TOP_SPEED * 35L / 100 ? "    TOO SOON!     "
                                               : "    HANG ON!      ";
    bb_sfx(SFX_BOOST);
  }

  across = away(car_x, 0);
  top = effective_top_speed();
  if (bb_btn(BB_DOWN) && !no_ctrl_t) {
    nitro_t = 0;
    speed = speed > brakes ? speed - brakes : 0;
  } else if (speed > top) {
    speed -= across > ROAD_HALF ? 40 : 26;
    if (speed < top) speed = top;
  } else if (bb_btn(BB_UP) && !no_ctrl_t) {
    if (speed < top) {
      dv = nitro_t ? 32 : ((top + 900 - speed) >> 3) * 41 >> 10; /* / 200 */
      speed += dv < 2 ? 2 : dv;
      if (speed > top) speed = top;
    }
  } else {
    speed = speed > 7 ? speed - 7 : 0;
  }

  update_road_bend();
  steer();
  across = away(car_x, 0);

  /* A rail along the water; on the land what stands there is solid
   * (update_traffic_and_pickups) */
  side = car_x < 0 ? -1 : 1;
  if (stage_water & (side < 0 ? WATER_LEFT : WATER_RIGHT)) {
    if (across >= RAIL_X) {
      car_x = side * (RAIL_X - 64);
      drift = 0;
      if (!rail_cd) {
        rail_cd = 15;
        speed = (int)(((long)speed * 82) / 100);
        hurt(40, side);
      }
    }
  } else if (across > GRASS_X) {
    car_x = side * GRASS_X;
    drift = 0;
  }

  /* 10 points per metre; 2880 speed units = 1 m */
  dist_rem += (unsigned int)speed;
  while (dist_rem >= 2880) {
    dist_rem -= 2880;
    ++dist_m;
    ++stage_m;
    score += 10;
  }

  if (!qm_done && dist_m >= QM_METRES) {
    qm_done = 1;
    call_out("", 0);
    ink = BB_WHITE;
    if (qm_frames < QM_LIMIT) { /* a quick car */
      ink = BB_YELLOW;
      add_extra(1000);
      bb_sfx(SFX_BOOST);
    }
    bb_text(21, 24, "1/4 MILE       ", ink);
    tenths(31, 24, qm_frames / 5, "S", ink);
  }

  if (stage_m >= stage_len) {
    end_stage();
    return;
  }
  update_spawning();
  update_traffic_and_pickups();
}

static void title(void) {
  start_trip(STATE_TITLE);
  bb_music(SONG_POSTCARD);
  bb_text(4, 22, "UP DOWN: RADIO     FIRE: DRIVE", BB_LIGHTGREY);
  bb_text(4, 23, "UP: GAS  DOWN: BRAKE  FIRE: N2O", BB_LIGHTGREY);
  if (best) {
    bb_text(14, 0, "HI", BB_YELLOW);
    bb_score(17, 0, best, 1, BB_WHITE);
  }
  do {
    bb_frame();
    draw_road();
    draw_sprites();
    if (bb_frames & 1) ++dist_m;
    bb_ai_choice(5);
    if (bb_btnp(BB_UP | BB_DOWN)) {
      station = (station + (bb_btnp(BB_UP) ? 4 : 1)) % 5;
      bb_music(station);
    }
    bb_text(15, 6, stations[station], BB_YELLOW);
    bb_text(15, 24, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
  } while (!bb_btnp(BB_FIRE));
  bb_music(station);
}

int main(void) {
  unsigned char n;
  bb_init();
  for (n = 6 * ROWS; n-- > 4 * ROWS;) make_row(n);
  for (;;) {
    title();
    start_trip(STATE_LIGHTS);
    while (state != STATE_RESULTS) {
      bb_frame();
      ++drawings;
      if (speed && drawings & 1) bb_char_scroll_down(TILE_LAND);
      if (!lights_t || lights_t > 2 * VIEWS * ROWS) {
        draw_road();
        draw_sprites();
      }
      do step_driving();
      while (state != STATE_RESULTS && bb_again());
      if (state == STATE_RESULTS) break;
      hud_tick();
      if (state == STATE_DRIVE && stage_m == 12)
        bb_text(16, 6, "       ", BB_WHITE);
    }
    for (n = 60; n; --n) bb_frame(); /* a fire meant for the nitro */
    do bb_frame();
    while (!bb_btnp(BB_FIRE));
  }
}
