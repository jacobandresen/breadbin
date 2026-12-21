/* Coast - OutRun-style summer road trip along an imaginary coast, with 3
 * radio stations, curving pseudo-3D road, 15 branching stages, traffic,
 * damage, postcards and nitrous.
 *
 *   left/right  steer      up  gas      down  brake      fire  nitrous
 *
 * Draws a 14-row pseudo-3D curving road straight into C64 screen/colour RAM
 * at a full 50 fps, with hardware sprites for the roadster, traffic and palms. */

#include "bb.h"
#include "assets.h"

#define SLOT_CAR_HI 0
#define SLOT_TRAF0  1
#define SLOT_TRAF1  2
#define SLOT_PALM0  3
#define SLOT_PALM1  4
#define SLOT_CAR    5
#define SLOT_TRAF2  6
#define SLOT_PICKUP 7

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
#define NITRO_TOP     9280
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
static const unsigned char shoulder_col[5] = {
  BB_YELLOW, BB_GREEN, BB_LIGHTGREEN, BB_ORANGE, BB_YELLOW};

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

/* Core game state */
static unsigned char station, state, stage, stages_driven, nitros, arrived_flag;
static unsigned char tyres_squeal, queen_spawned, queen_passed, qm_done;
static unsigned char free_road, bend_override_on;
static signed char bend_override, damage_side, cur_bend, cur_slope;
static unsigned char rail_cd, no_ctrl_t, invuln_t, spin_t, knocks;
static unsigned char close_streak, pc_spawned;
static unsigned int clock_f, nitro_t, state_t, lights_t, qm_frames;
static unsigned int dist_rem, stage_m, next_traf_m, next_bottle_m;
static unsigned long dist_m, score, extra_score, best;
static int speed, car_x, damage; /* damage: 0..1000 */

/* Traffic cars */
static unsigned char t_on[MAX_TRAF], t_flags[MAX_TRAF], t_sig[MAX_TRAF];
static int t_z[MAX_TRAF], t_zrem[MAX_TRAF], t_x[MAX_TRAF], t_target_x[MAX_TRAF],
  t_spd[MAX_TRAF];

/* Road pickups */
static unsigned char pk_on[MAX_PICKUP];
static int pk_z[MAX_PICKUP], pk_zrem[MAX_PICKUP], pk_x[MAX_PICKUP];

/* Roadside palms */
static unsigned char pz[2];

static void add_extra(unsigned long pts) {
  extra_score += pts;
  score += pts;
}

static void clear_traffic(void) {
  unsigned char i;
  for (i = 0; i < MAX_TRAF; ++i) {
    t_on[i] = TK_NONE;
    t_flags[i] = 0;
    t_sig[i] = 0;
  }
  for (i = 0; i < MAX_PICKUP; ++i) pk_on[i] = PK_NONE;
  bb_spr_hide(SLOT_TRAF0);
  bb_spr_hide(SLOT_TRAF1);
  bb_spr_hide(SLOT_TRAF2);
  bb_spr_hide(SLOT_PICKUP);
}

static void apply_sky(unsigned char row_idx) {
  /* 5-band VIC-II raster sky shifts per stage row (morning -> dusk) */
  static const unsigned char s1[5] = {BB_CYAN, BB_LIGHTBLUE, BB_CYAN, BB_ORANGE,
                                      BB_PURPLE};
  static const unsigned char s2[5] = {BB_LIGHTGREY, BB_LIGHTBLUE, BB_LIGHTGREY,
                                      BB_YELLOW, BB_PINK};
  static const unsigned char s3[5] = {BB_LIGHTGREEN, BB_GREEN, BB_LIGHTGREEN,
                                      BB_ORANGE, BB_BROWN};
  unsigned char k = row_idx < 5 ? row_idx : 4;
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, s1[k], s1[k]);
  bb_split(2, 6, s2[k], s2[k]);
  bb_split(3, 9, s3[k], BB_GREEN);
  bb_split(4, 11, BB_GREY, BB_GREY);
  bb_splits_on(5);
}

static const unsigned char third[40] = {
  0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3,  3,  4,  4,  4,  5,  5,  5,  6,  6,
  6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 12, 12, 12, 13};

static void put3(unsigned int off, unsigned int v, unsigned char col) {
  unsigned char d2 = 0, d1 = 0;
  if (v > 999) v = 999;
  while (v >= 100) {
    v -= 100;
    ++d2;
  }
  while (v >= 10) {
    v -= 10;
    ++d1;
  }
  BB_SCREEN[off] = (unsigned char)(48 + d2);
  BB_COLOR[off] = col;
  BB_SCREEN[off + 1] = (unsigned char)(48 + d1);
  BB_COLOR[off + 1] = col;
  BB_SCREEN[off + 2] = (unsigned char)(48 + v);
  BB_COLOR[off + 2] = col;
}

static void hud_corners(void) {
  unsigned char c = nitro_t ? BB_YELLOW : BB_WHITE;
  unsigned char dc = damage >= 700 ? BB_RED : BB_WHITE;
  unsigned int o23 = 23 * 40, o24 = 24 * 40;
  BB_SCREEN[o23 + 1] = 14;
  BB_COLOR[o23 + 1] = nitro_t ? BB_ORANGE : BB_CYAN; /* N */
  BB_SCREEN[o23 + 2] = 50;
  BB_COLOR[o23 + 2] = nitro_t ? BB_ORANGE : BB_CYAN; /* 2 */
  BB_SCREEN[o23 + 3] = 15;
  BB_COLOR[o23 + 3] = nitro_t ? BB_ORANGE : BB_CYAN; /* O */
  BB_SCREEN[o23 + 5] = (unsigned char)(48 + nitros);
  BB_COLOR[o23 + 5] = BB_WHITE;
  put3(o24 + 1, (unsigned int)(speed >> 4), c);
  BB_SCREEN[o24 + 4] = 11;
  BB_COLOR[o24 + 4] = BB_LIGHTGREY; /* K */
  BB_SCREEN[o24 + 5] = 13;
  BB_COLOR[o24 + 5] = BB_LIGHTGREY; /* M */
  BB_SCREEN[o24 + 6] = 8;
  BB_COLOR[o24 + 6] = BB_LIGHTGREY; /* H */
  BB_SCREEN[o24 + 31] = 4;
  BB_COLOR[o24 + 31] = dc; /* D */
  BB_SCREEN[o24 + 32] = 13;
  BB_COLOR[o24 + 32] = dc; /* M */
  BB_SCREEN[o24 + 33] = 7;
  BB_COLOR[o24 + 33] = dc; /* G */
  put3(o24 + 35, (unsigned int)(damage / 10), dc);
}

static void put5(unsigned int off, unsigned int v, unsigned char col) {
  static const unsigned int p10[5] = {10000u, 1000u, 100u, 10u, 1u};
  unsigned char i, d;
  unsigned int p;
  for (i = 0; i < 5; ++i) {
    d = 0;
    p = p10[i];
    while (v >= p) {
      v -= p;
      ++d;
    }
    BB_SCREEN[off + i] = (unsigned char)(48 + d);
    BB_COLOR[off + i] = col;
  }
}

static void hud_tick(void) {
  unsigned int ts = (clock_f + 49) / 50;
  unsigned int sc = score > 655350UL ? 65535U : (unsigned int)(score >> 3);
  unsigned char d1 = 0, tc = ts < 10 ? BB_RED : BB_YELLOW;
  put5(3, sc, BB_WHITE);
  if (ts > 99) ts = 99;
  while (ts >= 10) {
    ts -= 10;
    ++d1;
  }
  BB_SCREEN[2 * 40 + 19] = (unsigned char)(48 + d1);
  BB_COLOR[2 * 40 + 19] = tc;
  BB_SCREEN[2 * 40 + 20] = (unsigned char)(48 + ts);
  BB_COLOR[2 * 40 + 20] = tc;
}

static void hud(void) {
  unsigned int ts, sc;
  ts = (clock_f + 49) / 50;
  sc = score > 655350UL ? 65535U : (unsigned int)(score / 10UL);
  /* Row 0: OutRun top bar (coin + score left, stage right) */
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_num(3, 0, sc, 5, BB_WHITE);
  bb_text(30, 0, "STAGE", BB_GREY);
  bb_num(36, 0, stage_row_num[stage], 1, BB_WHITE);
  bb_text(37, 0, "/5", BB_GREY);
  /* Sky HUD (rows 1-2): place name left, big TIME center, status right */
  bb_text(1, 1, stage_names[stage], BB_WHITE);
  bb_text(18, 1, "TIME", BB_YELLOW);
  bb_num(19, 2, ts, 2, ts < 10 ? BB_RED : BB_YELLOW);
  bb_text(31, 1,
          nitro_t        ? "BOOST!"
          : tyres_squeal ? "SQUEAL"
                         : "FORK  ",
          BB_WHITE);
  hud_corners();
}

static void trigger_wreck(void) {
  damage = 1000;
  speed = 0;
  nitro_t = 0;
  spin_t = 0;
  state = STATE_WRECK;
  state_t = TIMEUP_FRAMES;
  bb_sfx(SFX_BUMP);
}

static void crash_car(signed char side) {
  int add;
  add = 150 + (int)(((long)300 * speed) / TOP_SPEED);
  damage += add;
  damage_side = side;
  close_streak = 0;
  nitro_t = 0;
  if (damage >= 1000) {
    trigger_wreck();
    return;
  }
  spin_t = SPIN_FRAMES;
  speed = 0;
  invuln_t = INVULN_FRAMES;
  bb_sfx(SFX_BUMP);
}

static void setup_stage(unsigned char st_idx) {
  stage = st_idx;
  stage_m = 0;
  pc_spawned = 0;
  next_traf_m = 120;
  next_bottle_m = 900;
  apply_sky(stage_row_num[stage] - 1);
}

static void start_trip(void) {
  bb_room(ROOM_DRIVE);
  bb_spr_size(SLOT_CAR_HI, 1, 1);
  bb_spr_size(SLOT_CAR, 1, 1);
  setup_stage(0);
  stages_driven = 0;
  arrived_flag = 0;
  clock_f = stage_frames[0];
  nitros = 1;
  nitro_t = 0;
  speed = 0;
  car_x = 0;
  damage = 0;
  damage_side = 1;
  cur_bend = 0;
  cur_slope = 0;
  tyres_squeal = 0;
  rail_cd = 0;
  no_ctrl_t = 0;
  invuln_t = 0;
  spin_t = 0;
  knocks = 0;
  close_streak = 0;
  dist_m = 0;
  dist_rem = 0;
  score = 0;
  extra_score = 0;
  qm_done = 0;
  qm_frames = 0;
  queen_spawned = 0;
  queen_passed = 0;
  free_road = 0;
  bend_override_on = 0;
  bend_override = 0;
  state = STATE_LIGHTS;
  lights_t = LIGHTS_FRAMES;
  state_t = 0;
  clear_traffic();
  pz[0] = 2;
  pz[1] = 9;
  hud();
}

static int effective_top_speed(void) {
  int base, top;
  base = TOP_SPEED - (int)(((long)TOP_SPEED * damage) / 4000);
  top = nitro_t ? (base << 1) : base;
  if (car_x > SHOULDER_HALF || car_x < -SHOULDER_HALF) {
    top = (int)(((long)top * 30) / 100);
  } else if (car_x > ROAD_HALF || car_x < -ROAD_HALF) {
    top = (int)(((long)top * 60) / 100);
  }
  return top;
}

static void update_road_bend(void) {
  unsigned char idx, cell, row;
  if (bend_override_on) {
    cur_bend = bend_override;
    cur_slope = 0;
    return;
  }
  if (free_road) {
    cur_bend = 0;
    cur_slope = 0;
    return;
  }
  idx = (unsigned char)(((unsigned long)stage_m * stage_map_len[stage]) /
                        stage_len_m[stage]);
  if (idx >= stage_map_len[stage]) idx = stage_map_len[stage] - 1;
  cell = stage_maps[stage_map_off[stage] + idx];
  row = cell & 0x0F;
  cur_bend = row_bend[row - 1];
  cur_slope = (signed char)(cell >> 4);
}

static void spawn_traffic_car(unsigned char kind, int z_q, int x_pos,
                              int spd16) {
  unsigned char i;
  for (i = 0; i < MAX_TRAF; ++i) {
    if (t_on[i] == TK_NONE) {
      t_on[i] = kind;
      t_z[i] = z_q;
      t_zrem[i] = 0;
      t_x[i] = x_pos;
      t_target_x[i] = x_pos;
      t_spd[i] = spd16;
      t_flags[i] = 0;
      t_sig[i] = 0;
      return;
    }
  }
}

static void spawn_pickup(unsigned char kind, int z_q, int x_pos) {
  unsigned char i;
  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] == PK_NONE) {
      pk_on[i] = kind;
      pk_z[i] = z_q;
      pk_zrem[i] = 0;
      pk_x[i] = x_pos;
      return;
    }
  }
}

static void update_spawning(void) {
  unsigned int gap, pc_step;
  unsigned char r, lo, hi, spd_kmh;
  int lane_x;
  if (free_road || state != STATE_DRIVE) return;

  /* Spawn the queen of the road once per trip on stage row 2+ */
  if (!queen_spawned && stages_driven >= 1 && stage_m >= 600) {
    queen_spawned = 1;
    next_traf_m = stage_m + 200;
    spawn_traffic_car(TK_QUEEN, 560, LANE_UNIT, 140 << 4);
  }

  /* Postcards evenly spaced across stage */
  if (pc_spawned < stage_postcards[stage]) {
    pc_step = stage_len_m[stage] / (stage_postcards[stage] + 1);
    if (stage_m >= (unsigned int)(pc_spawned + 1) * pc_step) {
      ++pc_spawned;
      r = bb_rnd();
      lane_x = (r & 1) ? 0 : LANE_UNIT;
      spawn_pickup(PK_POSTCARD, 520, lane_x);
    }
  }

  /* Nitrous bottle pickups */
  if (stage_m >= next_bottle_m && stage_m < stage_len_m[stage] - 300) {
    next_bottle_m = stage_m + 1400;
    spawn_pickup(PK_BOTTLE, 520, (bb_rnd() & 1) ? 0 : LANE_UNIT);
  }

  /* Regular traffic based on stage density */
  if (stage_m >= next_traf_m && stage_m < stage_len_m[stage] - 250) {
    gap = (unsigned int)(10000U / (unsigned int)stage_cars10[stage]);
    next_traf_m = stage_m + gap;
    lo = stage_slow[stage];
    hi = stage_fast[stage];
    r = bb_rnd();
    spd_kmh =
      lo + (unsigned char)((unsigned int)r * (unsigned int)(hi - lo) >> 8);
    if ((r & 3) == 0) {
      spawn_traffic_car(TK_ONCOMING, 600, -LANE_UNIT, (int)spd_kmh << 4);
    } else {
      lane_x = (r & 1) ? 0 : LANE_UNIT;
      spawn_traffic_car(TK_SAME, 600, lane_x, (int)spd_kmh << 4);
    }
  }
}

static void update_traffic_and_pickups(void) {
  unsigned char i, mult;
  int rel, dx, diff, new_spd;

  for (i = 0; i < MAX_TRAF; ++i) {
    if (t_on[i] == TK_NONE) continue;

    /* Oncoming driver AI: warns, brakes, edges over if player in lane 1 */
    if (t_on[i] == TK_ONCOMING && t_z[i] > 0 && t_z[i] < 300 && car_x < -128) {
      t_flags[i] |= TF_WARN | TF_EDGE;
      if (t_spd[i] > (40 << 4)) {
        t_spd[i] -= 32;
        if (t_spd[i] < (40 << 4)) t_spd[i] = (40 << 4);
      }
      if (t_x[i] > -1400) t_x[i] -= 12;
    }

    /* Lane-changing AI for same-way cars */
    if (t_on[i] == TK_SAME) {
      if (t_flags[i] & TF_SIGNAL) {
        if (t_sig[i] > 0) {
          --t_sig[i];
        } else if (t_z[i] < -48 || t_z[i] > 48) {
          /* Not beside player: begin moving over */
          t_flags[i] |= TF_MOVING;
        }
      }
      if (t_flags[i] & TF_MOVING) {
        if (t_x[i] < t_target_x[i]) {
          t_x[i] += 24;
          if (t_x[i] >= t_target_x[i]) {
            t_x[i] = t_target_x[i];
            t_flags[i] &= (unsigned char)~(TF_SIGNAL | TF_MOVING);
          }
        } else if (t_x[i] > t_target_x[i]) {
          t_x[i] -= 24;
          if (t_x[i] <= t_target_x[i]) {
            t_x[i] = t_target_x[i];
            t_flags[i] &= (unsigned char)~(TF_SIGNAL | TF_MOVING);
          }
        } else {
          t_flags[i] &= (unsigned char)~(TF_SIGNAL | TF_MOVING);
        }
      }
    }

    /* Relative longitudinal movement (t_z in 1/4 m, 720 speed-units = 1/4 m) */
    if (t_on[i] == TK_ONCOMING) {
      rel = -(speed + t_spd[i]);
    } else {
      rel = t_spd[i] - speed;
    }
    t_zrem[i] += rel;
    while (t_zrem[i] >= 720) {
      t_zrem[i] -= 720;
      ++t_z[i];
    }
    while (t_zrem[i] <= -720) {
      t_zrem[i] += 720;
      --t_z[i];
    }

    /* Collision check */
    if (state == STATE_DRIVE && !spin_t && !invuln_t && t_z[i] >= -16 &&
        t_z[i] <= 16) {
      dx = car_x > t_x[i] ? car_x - t_x[i] : t_x[i] - car_x;
      if (dx < CAR_HALF_W) {
        if (t_on[i] == TK_ONCOMING) {
          t_on[i] = TK_NONE;
          crash_car(car_x < t_x[i] ? 1 : -1);
          continue;
        }
        diff = speed > t_spd[i] ? speed - t_spd[i] : 0;
        damage += 90 + (int)(((long)300 * diff) / TOP_SPEED);
        damage_side = car_x < t_x[i] ? 1 : -1;
        new_spd = (int)(((long)t_spd[i] * 75) / 100);
        if (speed > new_spd) speed = new_spd;
        no_ctrl_t = NOCTRL_FRAMES;
        invuln_t = INVULN_FRAMES;
        close_streak = 0;
        ++knocks;
        nitro_t = 0;
        t_z[i] = 24;
        if (damage >= 1000) {
          trigger_wreck();
        } else {
          bb_sfx(SFX_BUMP);
        }
        continue;
      }
    }

    /* Passing & close pass check */
    if (t_z[i] < -16 && !(t_flags[i] & TF_PASSED)) {
      t_flags[i] |= TF_PASSED;
      if (t_on[i] == TK_QUEEN) queen_passed = 1;
      if (state == STATE_DRIVE && !spin_t && speed >= CLOSE_MIN_SPD) {
        dx = car_x > t_x[i] ? car_x - t_x[i] : t_x[i] - car_x;
        if (dx >= CAR_HALF_W && dx < CLOSE_MAX_DX) {
          mult = 1 + (close_streak / 3);
          if (mult > 5) mult = 5;
          add_extra((unsigned long)mult * 300UL);
          ++close_streak;
          bb_sfx(SFX_BOOST);
        }
      }
    }

    /* Despawn far behind or far ahead */
    if (t_z[i] < -120 || t_z[i] > 960) {
      t_on[i] = TK_NONE;
    }
  }

  /* Update pickups */
  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] == PK_NONE) continue;
    pk_zrem[i] -= speed;
    while (pk_zrem[i] <= -720) {
      pk_zrem[i] += 720;
      --pk_z[i];
    }
    if (state == STATE_DRIVE && !spin_t && pk_z[i] >= -16 && pk_z[i] <= 16) {
      dx = car_x > pk_x[i] ? car_x - pk_x[i] : pk_x[i] - car_x;
      if (dx < CAR_HALF_W) {
        if (pk_on[i] == PK_BOTTLE) {
          if (nitros < 3) {
            ++nitros;
            add_extra(500UL);
            bb_sfx(SFX_BOOST);
          }
        } else if (pk_on[i] == PK_POSTCARD) {
          add_extra(2000UL);
          bb_sfx(SFX_BOOST);
        }
        pk_on[i] = PK_NONE;
        continue;
      }
    }
    if (pk_z[i] < -80) pk_on[i] = PK_NONE;
  }
}

/* Fast direct screen+colour RAM pseudo-3D road renderer (rows 11..24). */
static void draw_road(void) {
  unsigned char r, x, half, left, right, stripe_on, curb_c, sh_c, wat, w, l1,
    l2;
  unsigned char lt, lc, rt, rc, road_t, road_c;
  int cx, road_x_vis;
  unsigned int row_off;
  unsigned char *s, *c;
  sh_c = shoulder_col[(stage_row_num[stage] - 1) % 5];
  wat = stage_water[stage];
  road_x_vis = car_x >> 6;
  if (road_x_vis < -46) road_x_vis = -46;
  if (road_x_vis > 46) road_x_vis = 46;

  for (r = 0; r < 14; ++r) {
    half = (unsigned char)(3 + r + ((r * 3) >> 2));
    cx = 20 + (((int)cur_bend * 2 * (int)(13 - r) * (int)(13 - r)) >> 6) -
         ((road_x_vis * (int)(r + 2)) >> 5);
    left =
      cx - half < 0 ? 0 : (cx - half > 38 ? 38 : (unsigned char)(cx - half));
    right =
      cx + half > 39 ? 39 : (cx + half < 1 ? 1 : (unsigned char)(cx + half));
    stripe_on = ((((unsigned int)dist_m >> 1) + (14 - r)) & 2) ? 1 : 0;
    curb_c = stripe_on ? BB_WHITE : BB_LIGHTGREY;
    road_t = stripe_on ? TILE_ROAD_ALT : 32;
    road_c = BB_DARKGREY;

    if (wat & WATER_LEFT) {
      lt = TILE_SEA;
      lc = BB_CYAN;
    } else {
      lt = TILE_SAND;
      lc = stripe_on ? BB_GREEN : BB_LIGHTGREEN;
    }
    if (wat & WATER_RIGHT) {
      rt = TILE_SEA;
      rc = BB_CYAN;
    } else {
      rt = TILE_SAND;
      rc = stripe_on ? (sh_c == BB_YELLOW ? BB_GREEN : sh_c) : BB_LIGHTGREEN;
    }

    row_off = (unsigned int)(11 + r) * 40;
    s = BB_SCREEN + row_off;
    c = BB_COLOR + row_off;

    for (x = 0; x < left; ++x) {
      s[x] = lt;
      c[x] = lc;
    }
    if (left > 0) {
      s[left] = TILE_CURB_R;
      c[left] = curb_c;
    }
    for (x = (unsigned char)(left + (left > 0 ? 1 : 0)); x < right; ++x) {
      s[x] = road_t;
      c[x] = road_c;
    }
    if (right < 39) {
      s[right] = TILE_CURB_R;
      c[right] = curb_c;
    }
    /* Two 3-lane white dashed lane dividers */
    w = (unsigned char)(right - left);
    if (stripe_on && w >= 6) {
      l1 = (unsigned char)(left + third[w]);
      l2 = (unsigned char)(right - third[w]);
      if (l1 > left && l1 < right) {
        s[l1] = TILE_STRIPE;
        c[l1] = BB_WHITE;
      }
      if (l2 > left && l2 < right) {
        s[l2] = TILE_STRIPE;
        c[l2] = BB_WHITE;
      }
    }
    for (x = (unsigned char)(right + 1); x < 40; ++x) {
      s[x] = rt;
      c[x] = rc;
    }
  }
}

static void draw_sprites(void) {
  unsigned char i, slot, depth, tx_col, wat;
  int sx, sy, road_x_vis;
  wat = stage_water[stage];
  road_x_vis = car_x >> 6;
  if (road_x_vis < -46) road_x_vis = -46;
  if (road_x_vis > 46) road_x_vis = 46;

  /* Player cyan convertible roadster (48x42 double-width + double-height!) */
  sx = 136 + (spin_t ? ((spin_t & 4) ? -8 : 8) : 0);
  sy = 152 + (nitro_t ? (bb_frames & 1) : 0);
  bb_spr(SLOT_CAR_HI, SPR_ROADSTER_HI, sx, sy);
  bb_spr_color(SLOT_CAR_HI, bb_btn(BB_DOWN) ? BB_PINK
                            : nitro_t       ? BB_YELLOW
                                            : BB_RED);
  bb_spr(SLOT_CAR, SPR_ROADSTER, sx, sy);
  if (spin_t && (bb_frames & 2))
    bb_spr_color(SLOT_CAR, BB_ORANGE);
  else if (nitro_t && (bb_frames & 2))
    bb_spr_color(SLOT_CAR, BB_WHITE);
  else if (bb_btn(BB_DOWN))
    bb_spr_color(SLOT_CAR, BB_LIGHTBLUE);

  /* Roadside palms */
  for (i = 0; i < 2; ++i) {
    if ((i == 0 && (wat & WATER_LEFT)) || (i == 1 && (wat & WATER_RIGHT))) {
      bb_spr_hide(SLOT_PALM0 + i);
      continue;
    }
    if ((bb_frames & 1) && speed) pz[i] += (unsigned char)((speed >> 9) + 1);
    if (pz[i] >= 14) pz[i] = 0;
    sy = 82 + pz[i] * 7;
    sx = (i == 0 ? 120 - pz[i] * 9 : 196 + pz[i] * 9) -
         (road_x_vis * (int)pz[i]) / 8;
    bb_spr(SLOT_PALM0 + i, SPR_PALM, sx, sy);
  }

  /* Up to 3 visible traffic cars (scaled in perspective: 1x1 -> 2x1 -> 2x2) */
  slot = 0;
  for (i = 0; i < MAX_TRAF && slot < 3; ++i) {
    if (t_on[i] == TK_NONE || t_z[i] < 0 || t_z[i] > 560) continue;
    depth = (unsigned char)(13 - (t_z[i] / 42));
    if (depth > 13) depth = 13;
    sy = 82 + depth * 6;
    tx_col = (unsigned char)(20 +
                             (((int)cur_bend * 2 * (int)(13 - depth) *
                               (int)(13 - depth)) >>
                              6) -
                             ((road_x_vis * (int)(depth + 2)) >> 5));
    sx = (int)tx_col * 8 + (int)((t_x[i] >> 7) * (int)(depth + 2) >> 2) -
         (depth > 8 ? 18 : 10);
    {
      unsigned char sslot = slot == 0   ? SLOT_TRAF0
                            : slot == 1 ? SLOT_TRAF1
                                        : SLOT_TRAF2;
      bb_spr_size(sslot, depth > 5 ? 1 : 0, depth > 9 ? 1 : 0);
      bb_spr(sslot, SPR_TRAFFIC, sx, sy);
      if (t_on[i] == TK_QUEEN)
        bb_spr_color(sslot, BB_YELLOW);
      else if (t_on[i] == TK_ONCOMING)
        bb_spr_color(sslot, (t_flags[i] & TF_WARN) && (bb_frames & 4) ? BB_WHITE
                                                                      : BB_RED);
      else if (t_flags[i] & TF_SIGNAL)
        bb_spr_color(sslot, (bb_frames & 4) ? BB_YELLOW : BB_CYAN);
    }
    ++slot;
  }
  while (slot < 3) {
    bb_spr_hide(slot == 0 ? SLOT_TRAF0 : slot == 1 ? SLOT_TRAF1 : SLOT_TRAF2);
    ++slot;
  }

  /* First visible pickup */
  bb_spr_hide(SLOT_PICKUP);
  for (i = 0; i < MAX_PICKUP; ++i) {
    if (pk_on[i] == PK_NONE || pk_z[i] < 0 || pk_z[i] > 560) continue;
    depth = (unsigned char)(13 - (pk_z[i] / 42));
    if (depth > 13) depth = 13;
    sy = 84 + depth * 7;
    tx_col = (unsigned char)(20 +
                             (((int)cur_bend * 2 * (int)(13 - depth) *
                               (int)(13 - depth)) >>
                              6) -
                             ((road_x_vis * (int)(depth + 2)) >> 5));
    sx = (int)tx_col * 8 + (int)((pk_x[i] >> 7) * (int)(depth + 2) >> 2) - 6;
    bb_spr(SLOT_PICKUP, SPR_PALM, sx, sy);
    bb_spr_color(SLOT_PICKUP, pk_on[i] == PK_POSTCARD ? BB_YELLOW : BB_CYAN);
    break;
  }
}

static void step_driving(void) {
  int top, asym, dv, steer_step, v_ratio, v_sq, push, pull, wat;
  unsigned char next_st;

  if (rail_cd) --rail_cd;
  if (no_ctrl_t) --no_ctrl_t;
  if (invuln_t) --invuln_t;

  /* Starting lights countdown */
  if (state == STATE_LIGHTS) {
    speed = 0;
    if (lights_t > 0) --lights_t;
    if (lights_t == 149)
      bb_text(15, 4, "READY 3", BB_YELLOW);
    else if (lights_t == 100)
      bb_text(15, 4, "READY 2", BB_YELLOW);
    else if (lights_t == 50)
      bb_text(15, 4, "READY 1", BB_YELLOW);
    if (lights_t == 0) {
      bb_text(15, 4, "  GO!  ", BB_LIGHTGREEN);
      state = STATE_DRIVE;
    }
    return;
  }

  /* Post-trip states (time up, arrived, wreck) */
  if (state == STATE_TIMEUP || state == STATE_ARRIVED || state == STATE_WRECK) {
    if (speed > 20)
      speed -= 20;
    else
      speed = 0;
    if (state_t > 0) --state_t;
    if (state_t == 0) {
      unsigned char prev = state;
      state = STATE_RESULTS;
      if (score > best) best = score;
      bb_music(BB_STOP);
      bb_text(10, 5,
              prev == STATE_ARRIVED ? "ARRIVED AT:"
              : prev == STATE_WRECK ? "  WRECKED! "
                                    : "  TIME UP! ",
              BB_YELLOW);
      bb_text(14, 7, stage_names[stage], BB_WHITE);
      bb_text(14, 9, "PRESS  FIRE", BB_WHITE);
    }
    return;
  }

  /* STATE_DRIVE */
  if (!qm_done) ++qm_frames;

  /* Clock ticks down */
  if (clock_f > 0) --clock_f;
  if (clock_f == 0) {
    nitro_t = 0;
    state = STATE_TIMEUP;
    state_t = TIMEUP_FRAMES;
    return;
  }

  /* Spin recovery */
  if (spin_t > 0) {
    speed = 0;
    tyres_squeal = 0;
    --spin_t;
    if (spin_t == 0) {
      car_x = 0; /* back on the road in lane 2 */
    }
    update_traffic_and_pickups();
    return;
  }

  /* Nitrous activation & countdown */
  if (nitro_t > 0) --nitro_t;
  if (nitros > 0 && nitro_t == 0 && !no_ctrl_t && bb_btnp(BB_FIRE)) {
    --nitros;
    nitro_t = NITRO_FRAMES;
    bb_sfx(SFX_BOOST);
  }

  /* Effective top speed */
  top = effective_top_speed();

  /* Gas, brake, coasting */
  if (bb_btn(BB_DOWN) && !no_ctrl_t) {
    nitro_t = 0;
    if (speed > 46)
      speed -= 46;
    else
      speed = 0;
  } else if (bb_btn(BB_UP) && !no_ctrl_t) {
    if (speed < top) {
      if (nitro_t) {
        dv = 32;
      } else {
        asym = top + 800;
        dv = (asym - speed + 100) / 200;
        if (dv < 2) dv = 2;
      }
      speed += dv;
      if (speed > top) speed = top;
    } else if (speed > top) {
      /* Ease back (from nitrous or off-road shoulder/grass) */
      dv = (car_x > ROAD_HALF || car_x < -ROAD_HALF) ? 40 : 26;
      speed -= dv;
      if (speed < top) speed = top;
    }
  } else {
    /* Coasting / rolling */
    if (speed > top) {
      dv = (car_x > ROAD_HALF || car_x < -ROAD_HALF) ? 40 : 26;
      speed -= dv;
      if (speed < top) speed = top;
    } else if (speed > 7) {
      speed -= 7;
    } else {
      speed = 0;
    }
  }

  /* Steering, centrifugal push, damage pull */
  update_road_bend();
  tyres_squeal = 0;
  if (speed > 0) {
    steer_step = 16 + (int)(((long)29 * speed) / TOP_SPEED);
    if (!no_ctrl_t) {
      if (bb_btn(BB_LEFT)) car_x -= steer_step;
      if (bb_btn(BB_RIGHT)) car_x += steer_step;
    }

    /* Centrifugal push: outward from bend, proportional to v^2 */
    if (cur_bend != 0) {
      v_ratio = (int)(((long)speed * 128) / TOP_SPEED);
      if (v_ratio > 256) v_ratio = 256;
      v_sq = (int)(((long)v_ratio * v_ratio) >> 7);
      push =
        (int)(((long)cur_bend * 45 * v_sq + (cur_bend > 0 ? 256 : -256)) >> 9);
      car_x -= push;
      if (push > steer_step || -push > steer_step) {
        tyres_squeal = 1;
        if (speed > 12) speed -= 12;
      }
    }

    /* Damage pull toward the side that was hit */
    if (damage > 0) {
      pull = (int)(((long)damage * 130 * speed + (long)5000 * TOP_SPEED) /
                   ((long)10000 * TOP_SPEED));
      car_x += damage_side * pull;
    }
  }

  /* Guardrails (along water) vs roadside trees */
  wat = stage_water[stage];
  if ((wat & WATER_LEFT) && car_x <= -RAIL_X) {
    car_x = -(RAIL_X - 64);
    if (rail_cd == 0) {
      damage += 40;
      damage_side = -1;
      speed = (int)(((long)speed * 82) / 100);
      rail_cd = 15;
      if (damage >= 1000)
        trigger_wreck();
      else
        bb_sfx(SFX_BUMP);
    }
  } else if ((wat & WATER_RIGHT) && car_x >= RAIL_X) {
    car_x = RAIL_X - 64;
    if (rail_cd == 0) {
      damage += 40;
      damage_side = 1;
      speed = (int)(((long)speed * 82) / 100);
      rail_cd = 15;
      if (damage >= 1000)
        trigger_wreck();
      else
        bb_sfx(SFX_BUMP);
    }
  } else if (car_x <= -TREE_X || car_x >= TREE_X) {
    crash_car(car_x < 0 ? -1 : 1);
    return;
  }

  /* Advance distance & score (10 points per metre; 2880 speed-units = 1 m) */
  dist_rem += (unsigned int)speed;
  while (dist_rem >= 2880) {
    dist_rem -= 2880;
    ++dist_m;
    ++stage_m;
    score += 10UL;
  }

  /* Quarter mile timer */
  if (!qm_done && dist_m >= QM_METRES) {
    qm_done = 1;
    if (qm_frames < QM_LIMIT) {
      add_extra(1000UL);
      bb_sfx(SFX_BOOST);
    }
  }

  /* Stage fork / checkpoint / destination */
  if (stage_m >= stage_len_m[stage] - 200 && stage_left[stage] != 0) {
    bb_text(8, 3, "FORK AHEAD: L EASY / R HARD", BB_WHITE);
  }
  if (stage_m >= stage_len_m[stage]) {
    bb_text(8, 3, "                           ", BB_WHITE);
    if (stage_left[stage] == 0) {
      /* Final stage: reached destination! */
      ++stages_driven;
      arrived_flag = 1;
      add_extra((unsigned long)((clock_f + 49) / 50) * 1000UL);
      nitro_t = 0;
      state = STATE_ARRIVED;
      state_t = ARRIVE_FRAMES;
      bb_sfx(SFX_BOOST);
      return;
    }
    /* Fork: sign in the middle */
    if (car_x > -SIGN_HALF_W && car_x < SIGN_HALF_W) {
      stage_m = stage_len_m[stage] - 20;
      crash_car(car_x < 0 ? -1 : 1);
      return;
    }
    next_st = (car_x < 0 ? stage_left[stage] : stage_right[stage]) - 1;
    ++stages_driven;
    add_extra((unsigned long)stage_row_num[stage] * 10000UL);
    clock_f += stage_frames[next_st];
    damage = damage > 300 ? damage - 300 : 0;
    clear_traffic();
    setup_stage(next_st);
    bb_sfx(SFX_BOOST);
    hud();
    return;
  }

  update_spawning();
  update_traffic_and_pickups();
}

static void title(void) {
  state = STATE_TITLE;
  bb_splits_clear();
  bb_colors(BB_BLUE, BB_LIGHTBLUE, BB_YELLOW, BB_WHITE);
  bb_spr_all_hide();
  bb_spr_size(SLOT_CAR, 0, 0);
  bb_spr_size(SLOT_TRAF0, 0, 0);
  bb_spr_size(SLOT_TRAF1, 0, 0);
  bb_spr_size(SLOT_TRAF2, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_CALYPSO + station);
  if (best) {
    bb_text(14, 21, "BEST", BB_YELLOW);
    bb_num(19, 21, best > 655350UL ? 65535U : (unsigned int)(best / 10UL), 5,
           BB_WHITE);
  }
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_LEFT) || bb_btnp(BB_UP)) {
      station = (station + 2) % 3;
      bb_music(SONG_CALYPSO + station);
    }
    if (bb_btnp(BB_RIGHT) || bb_btnp(BB_DOWN)) {
      station = (station + 1) % 3;
      bb_music(SONG_CALYPSO + station);
    }
    bb_text(9, 13, "RADIO: <", BB_WHITE);
    bb_text(17, 13, stations[station], BB_YELLOW);
    bb_text(29, 13, ">", BB_WHITE);
    bb_text(14, 15, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    if (bb_btnp(BB_FIRE)) break;
  }
}

int main(void) {
  bb_init();
  for (;;) {
    title();
    start_trip();
    while (state != STATE_RESULTS) {
      bb_frame();
      step_driving();
      if (state != STATE_RESULTS) {
        if (speed && (bb_frames & 3) == 0) bb_char_scroll_left(TILE_SEA);
        if (state == STATE_DRIVE && stage_m == 12)
          bb_text(15, 4, "       ", BB_WHITE);
        if (state != STATE_LIGHTS || lights_t == LIGHTS_FRAMES - 1) {
          draw_road();
          hud_corners();
        }
        draw_sprites();
        if ((bb_frames & 15) == 0) hud_tick();
      }
    }
    do bb_frame();
    while (!bb_btnp(BB_FIRE));
  }
}
