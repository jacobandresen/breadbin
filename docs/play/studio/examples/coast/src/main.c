/* Coast - OutRun-style summer road trip along an imaginary coast, with 3
 * radio stations, 15 branching stages, traffic, damage, postcards and nitrous.
 *
 *   left/right  steer      up  gas      down  brake      fire  nitrous
 *
 * The road is `roads`: pictures of a straight road seen from five places across
 * it, wider than the screen and made of the edge tiles in assets.mjs. Every
 * frame each of its 13 rows is copied only if it moved by a whole character or
 * its dashes changed; bb_split_x() moves the rows the pixels between. */

#include <string.h>
#include "bb.h"
#include "assets.h"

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

/* Tiles in the order of assets.mjs */
#define QUARTERS    (TILE_COIN + 2) /* quarter blocks, by their 4 bits */
#define TILE_EDGES  (TILE_LOGO + 1)
#define EDGE_SIDE   45 /* from a right edge to its left twin */
#define TILE_DASHES (TILE_EDGES + 2 * EDGE_SIDE)
#define DASH_SIDE   20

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
#define TREE_X        2400 /* roadside tree line */
#define CAR_HALF_W    512  /* 0.5 lanes */
#define CLOSE_MAX_DX  717  /* 0.5 + 0.2 lanes */
#define SIGN_HALF_W   200  /* fork divider sign */

/* Timers (50 Hz frames) */
#define LIGHTS_FRAMES 150 /* 3.0 s */
#define NITRO_FRAMES  300 /* 6.0 s */
#define SPIN_FRAMES   75  /* 1.5 s */
#define NOCTRL_FRAMES 25  /* 0.5 s */
#define INVULN_FRAMES 100 /* 2.0 s */
#define SIGNAL_FRAMES 75  /* 1.5 s */
#define TIMEUP_FRAMES 200 /* 4.0 s */
#define ARRIVE_FRAMES 250 /* 5.0 s */
#define QM_METRES     402 /* quarter mile */
#define QM_LIMIT      375 /* 7.5 s */

/* Traffic kinds and flags */
#define MAX_TRAF    4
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

/* Map cell encoding: high nibble = slope (0='-', 1='/', 2='\'), low nibble = row (1..7) */
#define ML(r) ((unsigned char)(0x00 | (r)))
#define MU(r) ((unsigned char)(0x10 | (r)))
#define MD(r) ((unsigned char)(0x20 | (r)))

static const char *const stations[3] = {"FM 1 CALYPSO", "FM 2 SURF   ",
                                        "FM 3 BOSSA  "};

static const char *const stage_names[15] = {
  "SALTHAVEN   ", "DUNE ROAD   ", "WINDMOOR    ", "GULL CLIFFS ",
  "PINEWOOD    ", "APPLE VALE  ", "7 BRIDGES   ", "LANTERN BAY ",
  "CHALK DOWNS ", "HEATHER RDG ", "SUNSET ISLE ", "LIGHTHOUSE  ",
  "SILVER LAKE ", "SKYLARK PK  ", "GOLD MARINA "};

/* Stage metadata (indexed 0..14 for stages 1..15) */
static const unsigned int stage_len_m[15] = {3040, 3270, 3220, 3520, 3400,
                                             3020, 3050, 3370, 3080, 3680,
                                             3110, 3500, 3480, 3550, 3790};
static const unsigned int stage_frames[15] = {2290, 2245, 2245, 2510, 2330,
                                              2110, 2110, 2640, 2245, 2685,
                                              1980, 2290, 2290, 2375, 2550};
static const unsigned char stage_cars10[15] = {
  60, 74, 82, 74, 89, 112, 134, 104, 104, 119, 104, 112, 119, 119, 149};
static const unsigned char stage_slow[15] = {
  110, 116, 116, 110, 116, 110, 116, 104, 116, 122, 110, 110, 116, 116, 122};
static const unsigned char stage_fast[15] = {
  160, 168, 168, 160, 168, 162, 174, 151, 168, 174, 162, 160, 168, 168, 180};
static const unsigned char stage_postcards[15] = {2, 3, 3, 3, 3, 3, 3, 3,
                                                  3, 3, 3, 3, 3, 3, 3};
static const unsigned char stage_left[15] = {2,  4,  5, 7, 8, 9, 11, 12,
                                             13, 14, 0, 0, 0, 0, 0};
static const unsigned char stage_right[15] = {3,  5,  6, 8, 9, 10, 12, 13,
                                              14, 15, 0, 0, 0, 0,  0};
static const unsigned char stage_water[15] = {WATER_LEFT,
                                              WATER_LEFT,
                                              0,
                                              WATER_RIGHT,
                                              0,
                                              0,
                                              WATER_LEFT | WATER_RIGHT,
                                              WATER_LEFT,
                                              0,
                                              0,
                                              WATER_LEFT | WATER_RIGHT,
                                              WATER_RIGHT,
                                              WATER_LEFT,
                                              0,
                                              WATER_RIGHT};
static const unsigned char stage_row_num[15] = {1, 2, 2, 3, 3, 3, 4, 4,
                                                4, 4, 5, 5, 5, 5, 5};

/* All 15 stage stretch maps concatenated */
static const unsigned char stage_maps[] = {
  /* 1: Salthaven (15) */
  ML(4), ML(3), MU(4), MD(5), ML(4), MU(2), MD(4), ML(6), MU(3), MD(4), ML(3),
  MU(5), MD(4), ML(5), ML(4),
  /* 2: Dune Road (14) */
  ML(4), MU(5), MD(4), ML(3), MU(4), MD(6), ML(3), MU(4), MD(4), ML(5), MU(2),
  MD(4), ML(5), ML(4),
  /* 3: Windmoor (15) */
  MU(4), MD(4), MU(2), MD(6), MU(4), MD(4), ML(2), MU(4), MD(6), MU(4), MD(3),
  ML(6), MU(4), MD(2), ML(4),
  /* 4: Gull Cliffs (15) */
  MU(4), ML(2), MD(4), MU(7), ML(4), MD(1), ML(5), MU(7), ML(4), MD(2), MU(6),
  MD(4), ML(1), ML(4), ML(5),
  /* 5: Pinewood (16) */
  ML(4), MU(2), MD(6), ML(2), MU(6), MD(4), ML(2), ML(6), MU(4), MD(2), ML(6),
  MU(1), MD(7), ML(4), ML(3), ML(5),
  /* 6: Apple Vale (15) */
  MU(4), MD(4), MU(3), MD(4), ML(5), MU(4), MD(4), ML(2), MU(4), MD(6), MU(4),
  MD(3), ML(4), MU(5), MD(4),
  /* 7: Seven Bridges (13) */
  MU(4), MD(3), ML(4), MU(5), MD(4), ML(3), MU(4), MD(5), ML(4), MU(3), MD(4),
  ML(5), ML(4),
  /* 8: Lantern Bay (17) */
  ML(4), ML(1), MU(4), MD(7), ML(4), MU(1), MD(4), ML(7), MU(4), MD(2), ML(6),
  ML(4), MU(1), MD(7), ML(4), ML(2), ML(4),
  /* 9: Chalk Downs (15) */
  MU(4), MD(4), MU(2), MD(4), MU(6), MD(4), ML(2), MU(4), MD(4), MU(6), MD(2),
  MU(4), MD(4), ML(6), ML(4),
  /* 10: Heather Ridge (12) */
  MU(4), MD(2), MU(6), MD(4), MU(2), MD(7), MU(4), MD(1), ML(7), MU(4), MD(2),
  ML(4),
  /* 11: Sunset Isle (12) */
  ML(4), MU(5), MD(4), ML(3), MU(4), MD(6), ML(4), MU(3), MD(4), ML(5), ML(2),
  ML(4),
  /* 12: Lighthouse Point (15) */
  MU(4), MD(1), MU(7), MD(4), ML(1), MU(5), MD(7), ML(4), MU(2), MD(6), MU(4),
  MD(1), ML(4), ML(6), ML(4),
  /* 13: Silver Lake (14) */
  ML(4), MU(6), MD(2), MU(4), MD(6), ML(2), MU(4), MD(6), ML(4), MU(1), MD(7),
  ML(4), ML(3), ML(4),
  /* 14: Skylark Peak (15) */
  MU(4), MU(2), MU(7), MD(4), MU(1), MU(7), MD(4), MD(1), MD(7), MU(4), MD(2),
  MD(6), MU(4), MD(2), ML(4),
  /* 15: Golden Marina (15) */
  ML(4), MU(2), MD(6), ML(4), MU(1), MD(7), MU(4), MD(1), ML(7), MU(4), MD(1),
  ML(6), MU(4), MD(3), ML(4)};

static const unsigned char stage_map_len[15] = {15, 14, 15, 15, 16, 15, 13, 17,
                                                15, 12, 12, 15, 14, 15, 15};
static const unsigned char stage_map_off[15] = {
  0, 15, 29, 44, 59, 75, 90, 103, 120, 135, 147, 159, 174, 188, 203};
static const signed char row_bend[7] = {5, 3, 2, 0, -2, -3, -5};

static const char *const endings[3] = {" TIME UP! ", "ARRIVED AT",
                                       " WRECKED! "};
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

/* Core game state */
static unsigned char station, state, stage, stages_driven, nitros, arrived_flag;
static unsigned char tyres_squeal, queen_spawned, queen_passed, qm_done;
static unsigned char free_road, bend_override_on;
static signed char bend_override, damage_side, cur_bend;
static unsigned char rail_cd, no_ctrl_t, invuln_t, spin_t, knocks;
static unsigned char close_streak, pc_spawned;
static unsigned int clock_f, nitro_t, state_t, lights_t, qm_frames;
static unsigned int dist_rem, stage_m, next_traf_m, next_bottle_m, next_pc_m;
static unsigned long dist_m, score, extra_score, best;
static int speed, car_x, damage; /* damage: 0..1000 */

/* Where we are on the stage's map */
static unsigned char stretch;
static unsigned int stretch_end;

/* Traffic cars */
static unsigned char t_on[MAX_TRAF], t_flags[MAX_TRAF], t_sig[MAX_TRAF];
static int t_z[MAX_TRAF], t_zrem[MAX_TRAF], t_x[MAX_TRAF], t_target_x[MAX_TRAF],
  t_spd[MAX_TRAF];

/* Road pickups */
static unsigned char pk_on[MAX_PICKUP];
static int pk_z[MAX_PICKUP], pk_zrem[MAX_PICKUP], pk_x[MAX_PICKUP];

/* A house or tree by the road */
static unsigned char side_img;
static int side_z, side_zrem, side_x;

/* The road as drawn */
static unsigned char roads[VIEWS][2][ROWS][WIDTH]; /* [1]: with dashes */
static unsigned char shown[ROWS]; /* its place, and 32 for dashes */
static unsigned char land_l, land_r, land_at[ROWS]; /* columns of land_l */
static signed char shift[ROWS], view;
static int bend;
static int across; /* |car_x| */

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

/* Draw row n / 2 of the pictures: for an odd n without its lane lines, then for
 * an even n the copy with them. */
static void make_row(unsigned char n) {
  unsigned char v = (n >> 1) / ROWS, r = (n >> 1) % ROWS, near_us = r > 2,
                *row = roads[v][0][r], s = 5 - v;
  mid = row + WIDTH / 2;
  if (n & 1) {
    memset(row, TILE_LAND, WIDTH);
    lay(TILE_EDGES + edges[near_us][s], s + 1 + near_us, s * r, 0);
    s = v + 1;
    lay(TILE_EDGES + EDGE_SIDE + edges[near_us][s], s + 1 + near_us, s * r, 1);
    memset(mid - s * r, 32, 6 * r);
    return;
  }
  memcpy(row + ROWS * WIDTH, row, WIDTH);
  mid += ROWS * WIDTH;
  if (!r) return;
  lay_dash(r, 3 - v);
  lay_dash(r, 1 - v);
}

/* Move the road to where the car is and the bend goes. */
static void draw_road(void) {
  unsigned char r = ROWS, x, end, m = (unsigned char)dist_m,
                half = bb_frames & 1, *c;
  unsigned int row;
  int cam = car_x / 3, step, at, d = 0;
  signed char v = cam < -384  ? -2
                  : cam > 384 ? 2
                              : (signed char)((cam + 128) >> 8);
  if (v != view) {
    view = v;
    memset(shown, 255, sizeof shown);
  }
  cam -= v * 256;
  bend += (cur_bend * 64 - bend) / 8;
  step = cam * 8;
  at = -cam * NEAR;
  while (r) {
    --r;
    x = at >> 8;
    d += bend;
    at += d + step;
    if ((r > 6) ^ half) continue; /* half the road a frame */
    if (x != (unsigned char)shift[r]) {
      shift[r] = x;
      bb_split_x(ROAD_SPLIT + r, x & 7);
    }
    x = (unsigned char)(x ^ 128) >> 3; /* 16: in the middle */
    if ((unsigned char)(m + row_m[r]) & 8) x |= 32;
    if (x != shown[r]) {
      shown[r] = x;
      row = (ROAD_ROW + r) * 40;
      x &= 31;
      memcpy(BB_SCREEN + row, roads[v + 2][shown[r] >> 5][r] + 32 - x, 40);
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
static unsigned char lines_at[141];

/* Show one of the pictures from `img` on at distance z (1/4 m), lane place x. */
static void draw_thing(unsigned char slot, unsigned char img, int z, int x) {
  unsigned char lines = lines_at[z >> 2], big = lines >= 36;
  x = 148 + shift[lines >> 3] + (((x >> 4) - view * 32) * lines >> 5);
  if (big) {
    x -= 12;
    lines -= 21;
  }
  if (x < -24 || x > 319) return;
  bb_spr_size(slot, big, big);
  if (big)
    img += lines < 31 ? 2 : 3;
  else
    img += lines < 12 ? 0 : lines < 18 ? 1 : lines < 26 ? 2 : 3;
  bb_spr(slot, img, x, HORIZON - 21 + lines);
}

static void draw_sprites(void) {
  unsigned char i, n = SLOT_THINGS, kind, blink = bb_frames & 4;
  int x = 112 + (car_x >> 4), y = 152 + (nitro_t ? blink >> 2 : 0);
  if (spin_t) x += blink ? 8 : -8;
  if (x < -24) x = -24;
  bb_spr(SLOT_BODY, SPR_BODY, x, y);
  bb_spr(SLOT_BODY + 1, SPR_BODY_R, x + 48, y);
  bb_spr(SLOT_TRIM, SPR_TRIM, x + 24, y - 18);
  if (bb_btn(BB_DOWN)) bb_spr_color(SLOT_TRIM, BB_PINK);
  if (nitro_t && blink) bb_spr_color(SLOT_TRIM, BB_YELLOW);
  if (bb_btn(BB_LEFT)) --x;
  if (bb_btn(BB_RIGHT)) ++x;
  bb_spr(SLOT_CABIN, SPR_CABIN, x + 24, y - 20);
  bb_spr(SLOT_CABIN + 1, SPR_CABIN_R, x + 48, y - 20);

  bb_spr_hide(SLOT_THINGS);
  bb_spr_hide(SLOT_THINGS + 1);
  for (i = 0; i < MAX_TRAF && n < SLOT_SIDE; ++i) {
    kind = t_on[i];
    if (kind == TK_NONE || t_z[i] < 0 || t_z[i] > 560) continue;
    draw_thing(n,
               kind == TK_QUEEN      ? SPR_TRUCK_8
               : kind == TK_ONCOMING ? SPR_VAN_8
                                     : SPR_HATCH_8,
               t_z[i], t_x[i]);
    if (blink && t_flags[i] & (TF_WARN | TF_SIGNAL)) bb_spr_color(n, BB_YELLOW);
    ++n;
  }
  if (bb_frames & 1) return;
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
  const unsigned char *d = digits + n * 6;
  unsigned int at = y * 40 + x;
  unsigned char i, *s = BB_SCREEN + at, *c = BB_COLOR + at;
  n |= color << 4;
  if (n == lit[x]) return;
  lit[x] = n;
  for (i = 0; i < 81; i += 40) {
    s[i] = QUARTERS + *d++;
    s[i + 1] = QUARTERS + *d++;
    c[i] = c[i + 1] = color;
  }
}

/* One part of the panel each frame. */
static void hud_tick(void) {
  unsigned char i, n = 0;
  unsigned int v;
  switch (bb_frames & 15) {
  case 0:
    i = (clock_f + 49) / 50;
    if (i > 99) i = 99;
    put_digit(17, 2, i / 10, i < 10 ? BB_RED : BB_YELLOW);
    put_digit(20, 2, i % 10, i < 10 ? BB_RED : BB_YELLOW);
    break;
  case 2:
  case 10:
    for (v = speed >> 4; v >= 100; v -= 100) ++n;
    i = (unsigned char)v;
    put_digit(1, 22, n, BB_WHITE);
    put_digit(4, 22, i / 10, BB_WHITE);
    put_digit(7, 22, i % 10, BB_WHITE);
    break;
  case 4:
    bb_score(3, 0, (unsigned int)(score / 10), 1, BB_WHITE);
    break;
  case 3:
    v = (stage_len_m[stage] - stage_m) / 100;
    bb_num(33, 1, v / 10, 1, BB_WHITE);
    bb_num(35, 1, v % 10, 1, BB_WHITE);
    break;
  case 5:
    bb_text(21, 24,
            nitro_t        ? "    NITROUS!     "
            : tyres_squeal ? "  TYRES SQUEAL   "
            : stage_left[stage] && stage_m >= stage_len_m[stage] - 200
              ? "< EASY FORK HARD >"
              : "                  ",
            BB_YELLOW);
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

static void clear_traffic(void) {
  memset(t_on, TK_NONE, sizeof t_on);
  memset(t_flags, 0, sizeof t_flags);
  memset(pk_on, PK_NONE, sizeof pk_on);
}

static void setup_stage(unsigned char st_idx) {
  unsigned char i,
    *c = BB_COLOR + 40 * (ROAD_ROW - 1),
    land = 8 + (st_idx == 1 || st_idx > 9 ? BB_YELLOW : BB_GREEN);
  stage = st_idx;
  stage_m = 0;
  pc_spawned = 0;
  stretch = 0;
  stretch_end = stage_len_m[stage] / stage_map_len[stage];
  next_pc_m = stage_len_m[stage] / (stage_postcards[stage] + 1);
  next_traf_m = 120;
  next_bottle_m = 900;
  land_l = stage_water[stage] & WATER_LEFT ? 8 + BB_BLUE : land;
  land_r = stage_water[stage] & WATER_RIGHT ? 8 + BB_BLUE : land;
  for (i = 0; i < 40; ++i)
    if ((c[i] & 7) > 4) c[i] = (c[i] & 8) | ((i < 20 ? land_l : land_r) & 7);
  memset(c + 40, land_r, 40 * ROWS);
  memset(shown, 255, sizeof shown);
  memset(shift, 0, sizeof shift);
  memset(land_at, 0, sizeof land_at);

  i = stage_row_num[stage] - 1;
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, sky_high[i], BB_BLACK, BB_LIGHTGREY, BB_WHITE);
  bb_split(2, 6, sky_low[i], BB_BLACK);
  for (i = 0; i < ROWS; ++i)
    bb_split(ROAD_SPLIT + i, ROAD_ROW + i, BB_DARKGREY, BB_BLACK);
  bb_split_text(ROAD_SPLIT + ROWS, ROAD_ROW + ROWS, BB_BLACK, BB_BLACK);
  for (i = 0; i <= ROAD_SPLIT + ROWS; ++i) bb_split_x(i, 0);
  bb_splits_on(ROAD_SPLIT + ROWS + 1);
  if (state == STATE_TITLE) return;
  bb_num(36, 0, stage_row_num[stage], 1, BB_WHITE);
  bb_text(1, 1, stage_names[stage], BB_WHITE);
  bb_text(28, 1, stage_left[stage] ? "FORK  .  KM" : "GOAL  .  KM", BB_WHITE);
}

/* A new trip at the start of stage 1, in `new_state`. */
static void start_trip(unsigned char new_state) {
  state = new_state;
  bb_spr_all_hide();
  bb_room(state == STATE_TITLE ? ROOM_TITLE : ROOM_DRIVE);
  bb_spr_size(SLOT_TRIM, 1, 1);
  bb_spr_size(SLOT_CABIN, 0, 0);
  bb_spr_size(SLOT_CABIN + 1, 0, 0);
  bb_spr_size(SLOT_BODY, 1, 0);
  bb_spr_size(SLOT_BODY + 1, 1, 0);
  setup_stage(0);
  clear_traffic();
  clock_f = stage_frames[0];
  nitros = 1;
  damage_side = 1;
  lights_t = LIGHTS_FRAMES;
  speed = car_x = damage = bend = side_z = 0;
  stages_driven = arrived_flag = tyres_squeal = queen_spawned = queen_passed =
    qm_done = free_road = bend_override_on = rail_cd = no_ctrl_t = invuln_t =
      spin_t = knocks = close_streak = 0;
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
  speed = 0;
  invuln_t = INVULN_FRAMES;
}

static int effective_top_speed(void) {
  int top = damage ? TOP_SPEED - damage * 29 / 25 : TOP_SPEED;
  if (nitro_t) top <<= 1;
  if (across > SHOULDER_HALF) return (int)(((long)top * 30) / 100);
  if (across > ROAD_HALF) return (int)(((long)top * 60) / 100);
  return top;
}

static void update_road_bend(void) {
  unsigned char idx;
  if (bend_override_on) {
    cur_bend = bend_override;
  } else if (free_road) {
    cur_bend = 0;
  } else {
    idx = stage_map_len[stage];
    while (stage_m >= stretch_end && stretch < idx - 1) {
      ++stretch;
      stretch_end =
        (unsigned int)((unsigned long)stage_len_m[stage] * (stretch + 1) / idx);
    }
    cur_bend =
      row_bend[(stage_maps[stage_map_off[stage] + stretch] & 0x0F) - 1];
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
    t_spd[i] = spd16;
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

static void update_spawning(void) {
  unsigned char r, lo;
  int lane_x;
  if (free_road) return;

  /* The queen of the road, once per trip from the second stage on */
  if (!queen_spawned && stages_driven >= 1 && stage_m >= 600) {
    queen_spawned = 1;
    next_traf_m = stage_m + 200;
    spawn_traffic_car(TK_QUEEN, 560, LANE_UNIT, 140 << 4);
  }

  /* Postcards evenly spaced across the stage */
  if (pc_spawned < stage_postcards[stage] && stage_m >= next_pc_m) {
    ++pc_spawned;
    next_pc_m += stage_len_m[stage] / (stage_postcards[stage] + 1);
    spawn_pickup(PK_POSTCARD, 520, (bb_rnd() & 1) ? 0 : LANE_UNIT);
  }

  if (stage_m >= next_bottle_m && stage_m < stage_len_m[stage] - 300) {
    next_bottle_m = stage_m + 1400;
    spawn_pickup(PK_BOTTLE, 520, (bb_rnd() & 1) ? 0 : LANE_UNIT);
  }

  if (stage_m >= next_traf_m && stage_m < stage_len_m[stage] - 250) {
    next_traf_m = stage_m + 10000U / stage_cars10[stage];
    lo = stage_slow[stage];
    r = bb_rnd();
    lane_x = (r & 3) == 0 ? -LANE_UNIT : (r & 1) ? 0 : LANE_UNIT;
    spawn_traffic_car((r & 3) == 0 ? TK_ONCOMING : TK_SAME, 600, lane_x,
                      (lo + ((unsigned int)r * (stage_fast[stage] - lo) >> 8))
                        << 4);
  }
}

/* Move something by `v` (1/16 km/h) for a frame: quarter metres, the rest in
 * *rem. */
static signed char quarters(int *rem, int v) {
  signed char n = 0;
  v += *rem;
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

static void update_car(unsigned char i) {
  unsigned char kind = t_on[i];
  int z = t_z[i], x = t_x[i], spd = t_spd[i], dx;

  /* Oncoming drivers warn, brake and edge over if we are in their lane */
  if (kind == TK_ONCOMING && z > 0 && z < 300 && car_x < -128) {
    t_flags[i] |= TF_WARN | TF_EDGE;
    if (spd > (40 << 4)) {
      spd -= 32;
      if (spd < (40 << 4)) spd = 40 << 4;
      t_spd[i] = spd;
    }
    if (x > -1400) x -= 12;
  }

  /* Changing lanes: not while beside us */
  if (kind == TK_SAME) {
    if (t_flags[i] & TF_SIGNAL) {
      if (t_sig[i])
        --t_sig[i];
      else if (z < -48 || z > 48)
        t_flags[i] |= TF_MOVING;
    }
    if (t_flags[i] & TF_MOVING) {
      dx = t_target_x[i] - x;
      if (dx > 24) {
        x += 24;
      } else if (dx < -24) {
        x -= 24;
      } else {
        x += dx;
        t_flags[i] &= (unsigned char)~(TF_SIGNAL | TF_MOVING);
      }
    }
  }

  z += quarters(&t_zrem[i], (kind == TK_ONCOMING ? -spd : spd) - speed);
  t_z[i] = z;
  t_x[i] = x;
  dx = away(car_x, x);

  if (z >= -16 && z <= 16 && dx < CAR_HALF_W && !invuln_t && !spin_t &&
      state == STATE_DRIVE) {
    if (kind == TK_ONCOMING) {
      t_on[i] = TK_NONE;
      crash_car(car_x < x ? 1 : -1);
      return;
    }
    dx = speed > spd ? speed - spd : 0;
    spd = (int)(((long)spd * 75) / 100);
    if (speed > spd) speed = spd;
    no_ctrl_t = NOCTRL_FRAMES;
    invuln_t = INVULN_FRAMES;
    close_streak = 0;
    ++knocks;
    nitro_t = 0;
    t_z[i] = 24;
    hurt(90 + (int)(((long)300 * dx) / TOP_SPEED), car_x < x ? 1 : -1);
    return;
  }

  if (z < -16 && !(t_flags[i] & TF_PASSED)) {
    t_flags[i] |= TF_PASSED;
    if (kind == TK_QUEEN) queen_passed = 1;
    if (state == STATE_DRIVE && !spin_t && speed >= CLOSE_MIN_SPD &&
        dx >= CAR_HALF_W && dx < CLOSE_MAX_DX) {
      add_extra((close_streak < 12 ? 1 + close_streak / 3 : 5) * 300U);
      ++close_streak;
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
        add_extra(pk_on[i] == PK_POSTCARD ? 2000 : 500);
        bb_sfx(SFX_BOOST);
        if (pk_on[i] == PK_BOTTLE) ++nitros;
      }
      pk_on[i] = PK_NONE;
    } else if (pk_z[i] < -80) {
      pk_on[i] = PK_NONE;
    }
  }

  side_z += quarters(&side_zrem, -speed);
  if (side_z <= 0) {
    i = bb_frames & 1;
    if (stage_water[stage] == WATER_LEFT) i = 1;
    if (stage_water[stage] == WATER_RIGHT) i = 0;
    side_x = i ? 2500 : -2500;
    side_z = 400;
    side_img = bb_frames & 2 ? SPR_HOUSE_8 : SPR_TREE_8;
    if (stage_water[stage] == (WATER_LEFT | WATER_RIGHT)) side_z = 0;
  }
}

/* The end of a stage: the goal, the sign between the roads, or a fork. */
static void end_stage(void) {
  unsigned char next_st = car_x < 0 ? stage_left[stage] : stage_right[stage];
  if (!next_st) {
    ++stages_driven;
    arrived_flag = 1;
    add_extra((clock_f + 49) / 50 * 1000UL);
    nitro_t = 0;
    state = STATE_ARRIVED;
    state_t = ARRIVE_FRAMES;
  } else if (across < SIGN_HALF_W) {
    stage_m = stage_len_m[stage] - 20;
    crash_car(car_x < 0 ? -1 : 1);
    return;
  } else {
    ++stages_driven;
    add_extra(stage_row_num[stage] * 10000UL);
    clock_f += stage_frames[--next_st];
    damage = damage > 300 ? damage - 300 : 0;
    clear_traffic();
    setup_stage(next_st);
  }
  bb_sfx(SFX_BOOST);
}

/* Steering, the push outward in bends and the pull of damage. */
static void steer(void) {
  static unsigned char at_speed; /* the next three are for this speed */
  static signed char at_bend;
  static int turn, push;
  unsigned char v;
  unsigned int force;
  tyres_squeal = 0;
  if (!speed) return;
  v = speed >> 6;
  if (v != at_speed || cur_bend != at_bend) {
    at_speed = v;
    at_bend = cur_bend;
    turn = 16 + (v * 13 >> 5);
    force = v * 113U >> 6; /* 128 at the top speed */
    if (force > 255) force = 255;
    push = cur_bend * (int)(force * force >> 7);
    push = (push * 11 + (push >> 2) + (cur_bend > 0 ? 64 : 0)) >> 7;
  }
  if (!no_ctrl_t) {
    if (bb_btn(BB_LEFT)) car_x -= turn;
    if (bb_btn(BB_RIGHT)) car_x += turn;
  }
  car_x -= push;
  if (push > turn || -push > turn) {
    tyres_squeal = 1;
    if (speed > 12) speed -= 12;
  }
  if (damage)
    car_x +=
      damage_side *
      (int)(((unsigned int)(damage >> 2) * (unsigned int)(speed >> 6) + 697) /
            1394);
}

static void step_driving(void) {
  int top, dv;
  signed char side;

  if (rail_cd) --rail_cd;
  if (no_ctrl_t) --no_ctrl_t;
  if (invuln_t) --invuln_t;

  if (state == STATE_LIGHTS) {
    if (lights_t) --lights_t;
    if (lights_t < sizeof lines_at)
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
      if (score > best) best = score;
      bb_music(BB_STOP);
      bb_text(15, 5, endings[state - STATE_TIMEUP], BB_YELLOW);
      bb_text(14, 6, stage_names[stage], BB_WHITE);
      bb_text(21, 24, "    PRESS FIRE    ", BB_WHITE);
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
    if (!--spin_t) car_x = 0; /* back on the road in lane 2 */
    update_traffic_and_pickups();
    return;
  }

  if (nitro_t) --nitro_t;
  if (nitros && !nitro_t && !no_ctrl_t && bb_btnp(BB_FIRE)) {
    --nitros;
    nitro_t = NITRO_FRAMES;
    bb_sfx(SFX_BOOST);
  }

  across = away(car_x, 0);
  top = effective_top_speed();
  if (bb_btn(BB_DOWN) && !no_ctrl_t) {
    nitro_t = 0;
    speed = speed > 46 ? speed - 46 : 0;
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

  /* A rail along the water, trees along the land */
  side = car_x < 0 ? -1 : 1;
  if (stage_water[stage] & (side < 0 ? WATER_LEFT : WATER_RIGHT)) {
    if (across >= RAIL_X) {
      car_x = side * (RAIL_X - 64);
      if (!rail_cd) {
        rail_cd = 15;
        speed = (int)(((long)speed * 82) / 100);
        hurt(40, side);
      }
    }
  } else if (across >= TREE_X) {
    crash_car(side);
    return;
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
    if (qm_frames < QM_LIMIT) {
      add_extra(1000);
      bb_sfx(SFX_BOOST);
    }
  }

  if (stage_m >= stage_len_m[stage]) {
    end_stage();
    return;
  }
  update_spawning();
  update_traffic_and_pickups();
}

static void title(void) {
  start_trip(STATE_TITLE);
  bb_music(SONG_CALYPSO + station);
  bb_text(4, 22, "LEFT RIGHT: RADIO  FIRE: DRIVE", BB_LIGHTGREY);
  bb_text(4, 23, "UP: GAS  DOWN: BRAKE  FIRE: N2O", BB_LIGHTGREY);
  if (best) {
    bb_text(14, 0, "HI", BB_YELLOW);
    bb_num32(17, 0, best, 7, BB_WHITE);
  }
  do {
    bb_frame();
    draw_road();
    draw_sprites();
    if (bb_frames & 1) ++dist_m;
    if (bb_btnp(BB_LEFT | BB_RIGHT)) {
      station = (station + (bb_btnp(BB_LEFT) ? 2 : 1)) % 3;
      bb_music(SONG_CALYPSO + station);
    }
    bb_text(14, 6, stations[station], BB_YELLOW);
    bb_text(15, 24, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
  } while (!bb_btnp(BB_FIRE));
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
      if (speed && bb_frames & 1) bb_char_scroll_down(TILE_LAND);
      if (!lights_t || lights_t > 2 * VIEWS * ROWS) {
        draw_road();
        draw_sprites();
      }
      step_driving();
      hud_tick();
      if (state == STATE_DRIVE && stage_m == 12)
        bb_text(16, 6, "       ", BB_WHITE);
    }
    do bb_frame();
    while (!bb_btnp(BB_FIRE));
  }
}
