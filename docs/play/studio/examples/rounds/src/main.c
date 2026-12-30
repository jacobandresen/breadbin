/* Rounds - Copenhagen dawn paper round on a cargo bike (1P or 2P tandem).
 * Made with the Breadbin Studio.
 *
 *   1P: left/right steer, up/down pedal/brake, fire throws toward held/nearest side
 *   2P tandem: port 2 steers & throws left, port 1 pedals & throws right
 *
 * Ride 46 houses from Assistens Kirkegaard to Amalienborg and Nyhavn's quay,
 * deliver papers through letterboxes, win over neighbours, and survive the week. */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbgame.h"

/* hardware sprite slots */
#define SLOT_BIKE_HI 0
#define SLOT_PAP0    1
#define SLOT_PAP1    2
#define SLOT_HZ0     3
#define SLOT_HZ1     4
#define SLOT_HZ2     5
#define SLOT_BIKE    6
#define SLOT_HZ3     7

/* game states */
#define ST_TITLE 0
#define ST_CARD  1
#define ST_PLAY  2
#define ST_CRASH 3
#define ST_TALLY 4
#define ST_CANAL 5
#define ST_WEEK  6
#define ST_OVER  7

/* sides */
#define SIDE_L 0
#define SIDE_R 1

/* street geometry in Q2 (1/4 px) */
#define BIKE_Y       153 /* its sprite's top */
#define ROWS         46
#define LOT_PX       110
#define LOT_Q2       440
#define WALL_L       336  /* 84 * 4 */
#define WALL_R       1584 /* 396 * 4 */
#define FENCE_L      504  /* 126 * 4 */
#define FENCE_R      1416 /* 354 * 4 */
#define CURB_L       600  /* 150 * 4 */
#define CURB_R       1320 /* 330 * 4 */
#define BIKE_LANE_L  652  /* 163 * 4 */
#define BIKE_LANE_R  1268 /* 317 * 4 */
#define CAR_LANE_L   832  /* 208 * 4 */
#define CAR_LANE_R   1088 /* 272 * 4 */
#define RAIL_L       712  /* 178 * 4 */
#define RAIL_R       1208 /* 302 * 4 */
#define MID_X        960  /* 240 * 4 */
#define RIDE_L       640  /* 160 * 4 */
#define RIDE_R       1280 /* 320 * 4 */
#define QUAY_L       640  /* (150 + 8 + 2) * 4 */
#define QUAY_R       960  /* (252 - 8 - 4) * 4 */
#define QUAY_MID     804  /* 201 * 4 */
#define BIKE_HW      32   /* 8 * 4 */
#define BIKE_HL      72   /* 18 * 4 */
#define BIKE_R_Q2    40   /* 10 * 4 */
#define STEP_Q2      64   /* 16 * 4 */
#define BOX_X_L      452  /* 113 * 4 */
#define BOX_X_R      1468 /* 367 * 4 */
#define BOX_D_Q2     96   /* 24 * 4 */
#define BOX_HALF_Q2  36   /* 9 * 4 */
#define DOOR_HALF_Q2 88   /* 22 * 4 */
#define SLOT_HALF_Q2 24   /* 6 * 4 */
#define FLY_Q2       600  /* 150 * 4 */
#define SKID_Q2      136  /* 34 * 4 */

/* landmarks & junctions in Q2 */
#define STOP_D_Q2      4824 /* (11*110 + 16 - 18 - 2) * 4 */
#define NEW_STREET_ROW 30
#define BRIDGE_ROW     20    /* and the next: the bridge in the street */
#define JD_Q2          12760 /* 29 * 440 */
#define MOUTH_HALF_Q2  360   /* 90 * 4 */
#define WORKS_D_Q2     13304 /* (30 * 110 + 26) * 4 */
#define STATUE_D_Q2    18040 /* 41 * 440 */
#define STATUE_HALF_Q2 64    /* 16 * 4 */
#define END_D_Q2       19360 /* 44 * 440 */

/* speeds in 1/10 px/s */
#define SPEED_MIN   820
#define CRUISE      1320
#define MARKET_MAX  1480
#define STEER_V_MAX 2150

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
int race_speed = 2050;         /* pedalling hard, in 1/10 px/s */
unsigned char steer_push = 30; /* how fast it leans over */

/* timers in frames (50 Hz) */
#define THROW_GAP_F 11  /* 0.22 s */
#define FLIGHT_F    25  /* 0.50 s */
#define CRASH_F     80  /* 1.60 s */
#define SAFE_F      100 /* 2.00 s */
#define CARD_F      150 /* 3.00 s */
#define TALLY_F     225 /* 4.50 s */
#define CANAL_F     900 /* 18.0 s */
#define CONT_F      450 /* 9.00 s */
#define SPLASH_F    25  /* 0.50 s */
#define CROSS_ROW   11  /* the side street */
#define CROSS_D_Q2  (CROSS_ROW * LOT_Q2)
#define LIGHT_CYCLE 550 /* 11.0 s */
#define LIGHT_GREEN 275 /* 5.50 s */
#define LIGHT_AMBER 335 /* 6.70 s */
#define CROSS_GO    345 /* the side street drives from 6.90 s */
#define CROSS_STOP  430 /* to 8.60 s */
#define ASSIST_F    150 /* 3.00 s */

/* hazard timing in frames */
#define CAR_TELL_F   60  /* 1.20 s */
#define DOG_TELL_F   45  /* 0.90 s */
#define DOG_CHASE_F  130 /* 2.60 s */
#define SPRAY_OFF_F  80  /* 1.60 s */
#define SPRAY_HISS_F 45  /* 0.90 s */
#define SPRAY_CYC_F  215 /* 4.30 s */
#define BUS_DWELL_F  160 /* 3.20 s */

/* scoring & limits */
#define MAX_PAPERS  40
#define START_LIVES 3
#define PTS_LBOX    250
#define PTS_STEP    100
#define PTS_SAMPLE  150
#define PTS_PERFECT 1000
#define PTS_KEPT    200

/* weather */
#define W_CLEAR   0
#define W_WIND    1
#define W_RAIN    2
#define W_FOG     3
#define W_MARKET  4
#define W_BUNDLES 5

/* house flags bitfield */
#define HF_HEARTS 0x03
#define HF_SUB    0x04
#define HF_DONE   0x08
#define HF_SAMP   0x10
#define HF_SAD    0x40

/* paper outcomes */
#define OUT_STREET    0
#define OUT_GARDEN    1
#define OUT_DOORSTEP  2
#define OUT_LETTERBOX 3
#define OUT_SAMPLE    4
#define OUT_SPLASH    5

/* hazard kinds */
#define HZ_CAR       0
#define HZ_DOG       1
#define HZ_SPRINKLER 2
#define HZ_BLADER    3
#define HZ_VAN       4
#define HZ_PUDDLE    5
#define HZ_PIGEONS   6
#define HZ_CART      7
#define HZ_STALL     8
#define HZ_WALKER    9
#define HZ_CYCLIST   10
#define HZ_CROSSCAR  11
#define HZ_BUS       12
#define HZ_TOURIST   13

/* hazard phases */
#define PH_WAIT  0
#define PH_TELL  1
#define PH_GO    2
#define PH_PAUSE 3
#define PH_AWAY  4
#define PH_HOME  5

/* hazard flags */
#define HZF_GONE     0x01
#define HZF_TOUCHED  0x02
#define HZF_ONCOMING 0x04
#define HZF_BUS      0x08
#define HZF_AWAKE    0x10 /* in awake[] */
#define HZF_RANG     0x20 /* its bell */
#define HZF_HELD     0x40 /* stands still: a red light, or someone ahead */

#define MAX_HAZARDS  36
#define MAX_PAP      6
#define MAX_TARGETS  24
#define FIRST_BOAT   20 /* from here on they are boats that sail */

typedef struct {
  unsigned char kind;
  unsigned char side;
  unsigned char phase;
  unsigned char flags;
  unsigned char seg;
  int x;
  int d;
  unsigned int t;
} Hazard;

typedef struct {
  int x;
  int d;
  int fx;
  int fd;
  unsigned char side;
  unsigned char by;
  unsigned char wall;
  unsigned char slid;
  unsigned char active;
  unsigned char landed;
  unsigned char t;
  unsigned char ft;
} Paper;

typedef struct {
  int x;
  int d;
  signed char vd;
  unsigned char hit;
} Target;

/* The street and the week are rooms in MAP. "the street" has the houses, from the bottom up: the first 23 in the left
 * half of the room, the rest in the right one; in each half the street's left side is on the left. A bus stop
 * stands on its side. From "monday" on, each room is a day, laid out the same way: where its cars, dogs and stalls are,
 * with its name, what the morning card tells, and its weather (a number: the W_ ones). */
#define HALF  23
#define DAYS  (ROOM_COUNT - ROOM_MONDAY)
#define TODAY (ROOM_MONDAY + day)
/* the room in BB_SPARE: house r's place, 20 columns of it */
#define HOUSE_AT(r) (BB_SPARE + (24 - (r) % HALF) * 40 + ((r) < HALF ? 0 : 20))
static unsigned char street[2][ROWS]; /* what stands there: a "map" tile */

/* ---- game state ---- */
static unsigned char state;
static unsigned char day;  /* 0..6 (Mon..Sun) */
static unsigned char week; /* 1.. */
static unsigned char lives;
static unsigned char papers;
static unsigned char two_player;
static unsigned char turned;    /* on new street after left turn */
static unsigned char run_count; /* consecutive letterboxes */

static unsigned long score, score2, best;

static int bike_x, bike_d; /* Q2 (1/4 px) */
static int bike_x_rem, bike_d_rem;
static int top_speed, cruise; /* the day's */
static unsigned char judged;  /* rows of houses left behind, */
static int judge_d;           /* and the next row's door */
static int steer_v;           /* 1/10 px/s */
static int speed;             /* 1/10 px/s */
static int heading;           /* 1/16 of bb_sin unit; 1024 = 90 deg left */

static unsigned int ride_t;    /* frames since day start */
static unsigned int state_t;   /* timer for current state */
static unsigned int cont_t;    /* continue offer timer (frames) */
static unsigned int stuck_t;   /* frames stuck at corner barrier */
static unsigned char safe_t;   /* invulnerability frames */
static unsigned char splash_t; /* puddle slowdown frames */
static unsigned char throw_cd[2];
static unsigned int cycle_next[2], cross_next[2];
static unsigned char light;    /* the lights' colour, 0 far from them */
static unsigned char cross_go; /* the side street may drive */

/* The day's sums, in the order they are shown */
enum { T_LBOX, T_STEP, T_SAMPLES, T_MISSES, T_LOST, T_WON };
static unsigned char tally[6];
static unsigned char house_st[2][ROWS];

static Hazard hazards[MAX_HAZARDS];
static unsigned char haz_n;
static Hazard *awake[MAX_HAZARDS]; /* those near the bike */
static unsigned char awake_n, asleep_i;
static Hazard *van;          /* the last one that woke */
static int fetch_x, fetch_d; /* the paper a dog runs to */
static Paper paps[MAX_PAP];
static Target targets[MAX_TARGETS];
static unsigned char targ_n;

/* scrolling visuals */
static int last_flew_q2;

/* ---- helpers ---- */

static unsigned char is_house(unsigned char c) {
  return c >= TILE_MAP_SUBSCRIBER && c <= TILE_MAP_NEIGHBOUR_DRIVE;
}

static int door_d_q2(unsigned char r) {
  return (int)r * LOT_Q2 + (LOT_Q2 / 2);
}

static signed char row_at_q2(int d) {
  int r;
  if (d < 0) return -1;
  r = d / LOT_Q2;
  if (r >= ROWS) return -1;
  return (signed char)r;
}

static unsigned char weather_now(void) {
  return room_weather[TODAY];
}

static int wind_now(void) {
  if (weather_now() != W_WIND) return 0;
  return (week & 1) ? -600 : 600;
}

static unsigned char pace_10(void) {
  return week > 2 ? 12 : 9 + week; /* the pace stops growing in week 3 */
}

/* This week's version of a speed. */
static int paced(int v) {
  return (int)(((long)v * pace_10()) / 10);
}

static unsigned char subscribers_count(void) {
  const unsigned char *h = house_st[0];
  unsigned char i, n = 0;
  for (i = 0; i < 2 * ROWS; ++i, ++h)
    if (*h & HF_SUB) ++n;
  return n;
}

static unsigned char run_multiple(void) {
  unsigned char m = 1 + run_count / 3;
  return m > 4 ? 4 : m;
}

static unsigned int worth_pts(unsigned int pts) {
  return weather_now() == W_BUNDLES ? pts * 2 : pts;
}

static void add_score(unsigned char by, unsigned int pts) {
  if (by == 1)
    score2 += pts;
  else
    score += pts;
}

static unsigned char light_is_green(void) {
  return (ride_t % LIGHT_CYCLE) < LIGHT_GREEN;
}

static unsigned char in_junction(void) {
  return state == ST_PLAY && !turned &&
         bike_d > (JD_Q2 - MOUTH_HALF_Q2 - BIKE_HL);
}

static unsigned char on_bridge(void) {
  return bike_d + BIKE_HL >= BRIDGE_ROW * LOT_Q2 &&
         bike_d - BIKE_HL < (BRIDGE_ROW + 2) * LOT_Q2;
}

static unsigned char hz_is_rider(unsigned char k) {
  return k == HZ_CYCLIST || k == HZ_TOURIST || k == HZ_BLADER;
}

static void hud(void) {
  unsigned char i, here = bike_d > 0 ? (bike_d >> 5) * 14 / (END_D_Q2 >> 5) : 0;
  bb_purse((unsigned int)(score / 10));
  bb_times(10, run_multiple());
  bb_hearts(36, lives, 0, 3, BB_RED);
  for (i = 0; i < 3; ++i)
    bb_set_tile_col(1 + i, 24, room_name[TODAY][i] & 63, BB_WHITE);
  bb_set_tile_col(6, 24, TILE_PAPERS, BB_WHITE);
  bb_num(8, 24, papers, 2, papers <= 3 ? BB_RED : BB_WHITE);
  bb_set_tile_col(12, 24, TILE_HOMES, BB_RED);
  bb_num(14, 24, subscribers_count(), 2, BB_WHITE);
  for (i = 0; i < 15; ++i)
    bb_set_tile_col(22 + i, 24, i == here ? TILE_HERE : TILE_WAY,
                    i <= here ? BB_YELLOW : BB_BLUE);
}

/* The sign in the top bar: the street's name, or for a while what has just happened. */
static const char *called, *hung; /* what to call out, and what hangs there */
static unsigned char call_t;

static void call_out(const char *s) {
  called = s;
  call_t = 22; /* drawings */
}

static void street_sign(void) {
  static const struct {
    unsigned char row; /* from this row of houses on */
    const char *name;
  } places[] = {{0, "ASSISTENS KIRKEGAARD"},
                {2, "NOERREBROGADE"},
                {11, "BLAAGAARDSGADE"},
                {12, "NOERREBROGADE"},
                {18, "SOEERNE"},
                {20, "DRONNING LOUISES BRO"},
                {22, "KOEBMAGERGADE"},
                {23, "RUNDETAARN"},
                {25, "STORE KONGENSGADE"},
                {26, "NYBODER"},
                {30, "FREDERIKSGADE"},
                {35, "MARMORKIRKEN"},
                {36, "FREDERIKSGADE"},
                {40, "AMALIENBORG SLOTSPLADS"},
                {42, "AMALIEHAVEN"},
                {255, ""}};
  static unsigned char at;
  const char *s = called;
  if (call_t) {
    --call_t;
  } else if (state == ST_CANAL) {
    s = "NYHAVN QUAY";
  } else if (in_junction() && heading < 512) {
    s = "TURN LEFT HERE";
  } else {
    if (bike_d < LOT_Q2)
      at = 0;
    else if ((unsigned int)bike_d >= places[at + 1].row * (unsigned int)LOT_Q2)
      ++at;
    s = places[at].name;
  }
  if (s == hung) return;
  hung = s;
  bb_text(13, 0, "                      ", BB_WHITE);
  bb_text(24 - (strlen(s) >> 1), 0, s, call_t ? BB_YELLOW : BB_WHITE);
}

/* ---- the street ---- */

/* It is drawn a row of tiles at a time, 64 of the ride's units each, from the lots that row lies in: 440 long, so 6 or
 * 7 rows. A side's 20 tiles are made from the wall to the middle; the right side has them the other way round. */
#define BIKE_ROW 20 /* the row the bike is on */

static unsigned char lot;   /* of the next row to come in at the top */
static unsigned int lot_at; /* how far into it */
static int next_row; /* which row that is, from the start of the street */
static unsigned char line[20];

static unsigned char door_tile(unsigned char s, unsigned char r) {
  return house_st[s][r] & HF_DONE  ? TILE_DONE_DOOR
         : house_st[s][r] & HF_SUB ? TILE_SUB_DOOR
                                   : TILE_DOOR;
}

/* Water from one of its tiles to before another */
static void ripples(unsigned char from, unsigned char to) {
  unsigned char x;
  for (x = from; x < to; ++x)
    line[x] = (x * 3 + next_row * 5) & 7 ? TILE_RIPPLE : TILE_WATER;
}

static void make_side(unsigned char s) {
  unsigned char k = lot_at >> 6, r = lot < ROWS ? lot : ROWS - 1, x, wall,
                c = state == ST_CANAL ? 0 : street[s][r];
  if (c == TILE_MAP_SIDE_STREET || c == TILE_MAP_CORNER) {
    memset(line, 32, sizeof line);
    if (k == 3)
      for (x = 0; x < 12; x += 3) line[x] = TILE_SIDE_DASH;
    if ((k == 0 && street[s][r - 1] != c) || (k == 6 && street[s][r + 1] != c))
      line[15] = line[17] = line[19] = TILE_ZEBRA;
    line[13] = line[14] = TILE_CROSSING;
    if (r == CROSS_ROW && (k == 0 || k == 6)) line[12] = TILE_LIGHT;
    return;
  }
  wall = TILE_WINDOW + ((lot * 3 + s * 2) & 3) * 4;
  if (!c) { /* Nyhavn: houses and terraces along the water */
    memset(line, k ? wall : wall + 2, 4);
    if (k == 3) line[3] = TILE_DOOR;
    memset(line + 4, TILE_PAVE, 16);
    if (s == SIDE_R) ripples(5, 20);
    line[s ? 4 : 19] = TILE_KERB;
    return;
  }
  memset(line + 13, 32, 7);
  memset(line + 7, TILE_PAVE, 5);
  line[10] = TILE_FENCE;
  line[12] = TILE_KERB;
  line[14] = TILE_LANE;
  if (k == 1) line[13] = TILE_BIKE_MARK;
  if (c == TILE_MAP_BRIDGE) {
    ripples(0, 9);
    line[9] = TILE_RAILING;
    return;
  }
  if ((lot + s) & 1 && (k == 4 || k == 5)) {
    line[10] = k == 5 ? TILE_TREE : TILE_TREE_FOOT;
    line[11] = line[10] + 1;
  }
  if ((lot & 3) == 2 && (k == 5 || k == 6)) { /* a flag shows the wind */
    x = k == 5;
    if (wind_now() > 0)
      line[9] = x ? TILE_FLAG_UP : TILE_FLAG_UP_TIP;
    else if (wind_now())
      line[9] = x ? TILE_FLAG_DOWN_TIP : TILE_FLAG_DOWN;
    else if (!x && (lot >> 2 & 1) == s)
      line[9] = TILE_FLAG_DOWN; /* limp */
  }
  if (c == TILE_MAP_PARK || c == TILE_MAP_SQUARE) {
    for (x = 0; x < 9; ++x)
      line[x] = (x * 5 + next_row * 3) & 7 ? TILE_LAWN : TILE_BUSH;
    return;
  }
  line[0] = TILE_ROOF;
  if (k == 0) {
    memset(line + 1, wall + 2, 6);
    return;
  }
  for (x = 1; x < 6; ++x) line[x] = wall + ((x * 5 + next_row * 3) >> 2 & 1);
  line[6] = wall + 3;
  if (!is_house(c)) { /* a shop */
    if (k < 6) line[7] = line[8] = TILE_AWNING;
  } else if (k == 3) {
    line[6] = door_tile(s, r);
    if (house_st[s][r] & HF_SUB) {
      line[7] = TILE_GLOW;
      line[8] = TILE_LOVE;
    }
  } else if (k == 4) {
    line[9] = house_st[s][r] & HF_SUB ? TILE_LETTERBOX : TILE_BIN;
  }
}

/* Every third house: a street lamp on wires across the street, lit until the morning is there, and pennants on market
 * day. */
static void hang_over(unsigned char *at, unsigned char *ink) {
  static const unsigned char colors[4] = {BB_RED, BB_YELLOW, BB_CYAN, BB_GREEN};
  unsigned char k = lot_at >> 6, x, t, c;
  if (state == ST_CANAL || lot >= ROWS || lot % 3) return;
  if (k != 1 && (k != 6 || weather_now() != W_MARKET)) return;
  c = street[0][lot];
  if (c == TILE_MAP_SIDE_STREET || c == TILE_MAP_CORNER ||
      c == TILE_MAP_BRIDGE || c == TILE_MAP_SQUARE)
    return;
  for (x = 7; x < 33; ++x) {
    t = at[x];
    if (t != 32 && t != TILE_PAVE && t != TILE_DASH) continue;
    c = 0;
    if (k == 6) {
      t = t == TILE_PAVE ? TILE_PENNANT_PAVE : TILE_PENNANT;
      c = colors[x & 3];
    } else {
      t = t == TILE_PAVE ? TILE_WIRE_PAVE : TILE_WIRE;
    }
    at[x] = t;
    ink[x] = (bb_tile_color[t] & 8) | c;
  }
  if (k == 6) return;
  at[19] = TILE_LAMP;
  at[20] = TILE_LAMP + 1;
  ink[19] = ink[20] = 8 | (lot < 12 ? BB_YELLOW : BB_WHITE);
}

/* Draw the next row of the street at line y. */
static void draw_row(unsigned char y) {
  unsigned char x, t, *at = BB_SCREEN + y * 40, *ink = BB_COLOR + y * 40;
  make_side(SIDE_L);
  for (x = 0; x < 20; ++x) {
    t = line[x];
    at[x] = t;
    ink[x] = bb_tile_color[t];
  }
  make_side(SIDE_R);
  for (x = 0; x < 20; ++x) {
    t = line[19 - x];
    if (t >= TILE_KERB && t < TILE_COIN) t ^= 1;
    at[20 + x] = t;
    ink[20 + x] = bb_tile_color[t];
  }
  if (next_row & 1 && at[20] == 32) {
    at[20] = TILE_DASH;
    ink[20] = bb_tile_color[TILE_DASH];
  }
  hang_over(at, ink);
  ++next_row;
  lot_at += 64;
  if (lot_at >= LOT_Q2) {
    lot_at -= LOT_Q2;
    ++lot;
  }
}

/* Draw the street the bike is in, from line `top` down. */
static void draw_street(unsigned char top) {
  unsigned char y;
  unsigned int at;
  next_row = (bike_d >> 6) + BIKE_ROW - 23;
  at = next_row < 0 ? 0 : next_row * 64; /* (the quay starts at 0) */
  lot = at / LOT_Q2;
  lot_at = at % LOT_Q2;
  for (y = 23; y >= top; --y) draw_row(y);
}

/* The street follows the bike, all of it at once: in parts, a row would show twice where they meet. */
static void scroll_street(void) {
  if (next_row >= (bike_d >> 6) + BIKE_ROW) return;
  bb_scroll_down(1, 23);
  draw_row(1);
  if ((next_row & 7) == 0) hud();
}

/* Colour the lights at the side street's corners. */
static void show_lights(void) {
  static const unsigned char rows[2] = {(CROSS_D_Q2 + 63) >> 6,
                                        ((CROSS_D_Q2 + 63) >> 6) + 6};
  unsigned char i, *ink;
  int y;
  for (i = 0; i < 2; ++i) {
    y = next_row - rows[i];
    if (y < 1 || y > 23) continue;
    ink = BB_COLOR + y * 40;
    ink[12] = ink[27] = light | 8;
  }
}

/* A house's door has changed while in sight. */
static void show_door(unsigned char s, unsigned char r) {
  int y = next_row - (door_d_q2(r) >> 6);
  if (y > 0 && y < 24)
    bb_set_tile_col(s ? 33 : 6, y, door_tile(s, r),
                    bb_tile_color[door_tile(s, r)]);
}

/* ---- route & day setup ---- */

static void reset_route(void) {
  unsigned char s, r, c;
  bb_room_get(ROOM_THE_STREET, BB_SPARE);
  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS; ++r) {
      c = street[s][r] = HOUSE_AT(r)[s ? 18 : 1];
      house_st[s][r] =
        c == TILE_MAP_SUBSCRIBER || c == TILE_MAP_SUBSCRIBER_DRIVE ? HF_SUB | 2
                                                                   : 2;
    }
  }
}

/* Where each kind stands on the left and right (0: where the day's room has it),
 * half its width and length if it can be hit, how near the bike wakes it, and
 * its speed on each side once it goes (1/10 px/s). */
static const int hz_x[14][2] = {
  {432, 1488},                  /* car in its drive */
  {BOX_X_L + 16, BOX_X_R - 16}, /* dog */
  {448, 1472},                  /* sprinkler */
  {BIKE_LANE_L, BIKE_LANE_R},   /* blader */
  {BIKE_LANE_L, CAR_LANE_R},    /* van */
  {0, 0},                       /* puddle */
  {0, 0},                       /* pigeons */
  {BIKE_LANE_L, BIKE_LANE_R},   /* cart */
  {CURB_L, CURB_R},             /* stall */
  {560, 1360},                  /* walker */
  {BIKE_LANE_L, BIKE_LANE_R},   /* cyclist */
  {-160, 2080},                 /* crossing car */
  {CURB_L + 168, CURB_R - 168}, /* bus */
  {BIKE_LANE_L, BIKE_LANE_R}    /* tourist */
};
static const unsigned char hz_half[14][2] = {
  {76, 40}, {28, 36},   {0, 0},   {24, 28}, {52, 120}, {0, 0},    {0, 0},
  {0, 0},   {100, 128}, {24, 28}, {24, 52}, {80, 40},  {52, 176}, {24, 52}};
static const int hz_wake[14] = {1320, 1080,  -9999, 2000, 1680,  -9999, 520,
                                2000, -9999, 2000,  2000, -9999, 1680,  2000};
static const int hz_go[14][2] = {
  {0, 0},       {0, 0}, {0, 0}, {-700, -700}, {620, 620}, {0, 0}, {0, 0},
  {-240, -240}, {0, 0}, {0, 0}, {-850, 580},  {0, 0},     {0, 0}, {-950, 800}};
/* The same a frame, in quarter pixels. */
static const signed char hz_step[14][2] = {
  {0, 0},   {0, 0}, {0, 0}, {-5, -5}, {4, 4}, {0, 0}, {0, 0},
  {-1, -1}, {0, 0}, {0, 0}, {-6, 4},  {0, 0}, {0, 0}, {-7, 6}};

static Hazard *init_hazard(Hazard *h, unsigned char kind, unsigned char side,
                           unsigned char row, int xpx) {
  int d = door_d_q2(row);
  if (kind == HZ_CAR) d += 120;
  if (kind == HZ_DOG) d -= 120;
  if (kind == HZ_SPRINKLER) d -= 136;
  if (kind == HZ_CROSSCAR) d += side ? 80 : -80;
  memset(h, 0, sizeof(Hazard));
  h->kind = kind;
  h->side = side;
  h->seg = d >= NEW_STREET_ROW * LOT_Q2;
  h->x = hz_x[kind][side] ? hz_x[kind][side] : xpx * 4;
  h->d = d;
  return h;
}

/* Everything on the street that room n has. The tiles from TILE_MAP_CAR on stand in the order of the HZ_ kinds; in the
 * place of the two that come by themselves are the car and the bus of the other lane, and last is a bus stop. A puddle
 * and the pigeons are where they are painted, a column 8 pixels, the rest where their kind stands on that side. */
static void put_out(unsigned char n) {
  static unsigned char r, x, k;
  static const unsigned char *at;
  Hazard *h;
  bb_room_get(n, BB_SPARE);
  for (r = 0; r < ROWS; ++r) {
    at = HOUSE_AT(r);
    for (x = 0; x < 20; ++x) {
      k = at[x] - TILE_MAP_CAR;
      if (k > TILE_MAP_BUS_STOP - TILE_MAP_CAR || haz_n > MAX_HAZARDS - 4)
        continue;
      if (k == HZ_CROSSCAR || k == HZ_BUS) {
        h = init_hazard(&hazards[haz_n++], HZ_CAR, SIDE_L, r, 0);
        h->x = CAR_LANE_L;
        h->d = door_d_q2(r);
        h->flags = k == HZ_BUS ? HZF_ONCOMING | HZF_BUS : HZF_ONCOMING;
      } else {
        if (k == TILE_MAP_BUS_STOP - TILE_MAP_CAR) k = HZ_BUS;
        init_hazard(&hazards[haz_n++], k, x < 10 ? SIDE_L : SIDE_R, r,
                    160 + x * 8);
      }
    }
  }
}

static void load_day(void) {
  unsigned char s, r;

  top_speed = weather_now() == W_MARKET ? MARKET_MAX : paced(race_speed);
  cruise = paced(CRUISE);
  awake_n = 0;
  judged = 0;
  judge_d = LOT_Q2 / 2;
  haz_n = 0;
  put_out(ROOM_THE_STREET); /* the bus stops */
  put_out(TODAY);

  memset(paps, 0, sizeof paps);
  bike_x = BIKE_LANE_R;
  bike_d = LOT_Q2 + (LOT_Q2 / 5); /* 1.2 * LOT */
  speed = CRUISE;
  bike_x_rem = bike_d_rem = steer_v = heading = 0;
  safe_t = splash_t = turned = throw_cd[0] = throw_cd[1] = 0;
  stuck_t = ride_t = cycle_next[0] = cycle_next[1] = 0;
  cross_next[0] = cross_next[1] = 0;
  van = 0;

  for (s = 0; s < 2; ++s)
    for (r = 0; r < ROWS; ++r) house_st[s][r] &= HF_HEARTS | HF_SUB;
}

/* Show the street from line `top` down, under a sky of this colour. */
static void show_street(unsigned char top, unsigned char sky) {
  bb_spr_all_hide();
  draw_street(top);
  bb_split_text(0, 0, sky, BB_BLACK);
  bb_split_mc(1, top, BB_DARKGREY, BB_BLACK, BB_GREY, BB_PINK);
  bb_split_text(2, 24, BB_BLACK, BB_BLACK);
  bb_splits_on(3);
}

static void setup_street_gfx(void) {
  bb_cls(32, BB_BLACK);
  show_street(1, BB_BLACK);
  hung = 0;
  hud();
}

static void set_papers(unsigned char n) {
  papers = n > MAX_PAPERS ? MAX_PAPERS : n;
}

/* A dark card over the street, from row y to the last */
static void card(unsigned char y, unsigned char last) {
  for (; y <= last; ++y)
    bb_text(5, y, "                              ", BB_WHITE);
}

static void begin_day(void) {
  load_day();
  set_papers(subscribers_count() + (weather_now() == W_BUNDLES ? 3 : 8));
  memset(tally, 0, sizeof tally);
  state = ST_CARD;
  state_t = CARD_F;
  bb_spr_all_hide();
  setup_street_gfx();
  bb_music(!day                                      ? SONG_DISCO
           : weather_now() && weather_now() <= W_FOG ? SONG_GRUNGE
           : week > 1 || TODAY > ROOM_FRIDAY         ? SONG_RUSH
                                                     : SONG_MORNING);
  card(5, 17);
  bb_text(16, 6, "WEEK", BB_CYAN);
  bb_score(21, 6, week, 0, BB_CYAN);
  bb_middle(40, 8, room_name[TODAY], BB_YELLOW);
  bb_middle(40, 11, room_tell[TODAY], BB_WHITE);
  bb_text(13, 14, "ROUND    HOMES", BB_CYAN);
  bb_num(19, 14, subscribers_count(), 2, BB_CYAN);
  bb_text(15, 16, "PAPERS", BB_WHITE);
  bb_num(22, 16, papers, 2, BB_WHITE);
}

/* A game, or the rest of one that is continued. */
static void begin_ride(void) {
  score = score2 = 0;
  lives = START_LIVES;
  run_count = 0;
  begin_day();
}

static void start_game(void) {
  week = 1;
  day = 0;
  reset_route();
  begin_ride();
}

static void join_tandem(void) {
  if (two_player) return;
  two_player = 1;
  call_out("2P THROWS RIGHT");
  bb_sfx(SFX_DELIVER);
}

static void push_bike(int v) {
  steer_v = bb_clamp(steer_v + v, -STEER_V_MAX, STEER_V_MAX);
}

/* ---- papers & throwing ---- */

/* Where the paper thrown from x, d lands, and when. */
static void calc_flight(Paper *p) {
  int vd = speed / 2 + wind_now(), /* 1/10 px/s */
    reach = p->side ? WALL_R - p->x : p->x - WALL_L, flown = FLY_Q2;
  if (reach < 0) reach = 0;
  p->slid = 0;
  p->ft = FLIGHT_F;
  if (reach <= FLY_Q2) {
    flown = reach;
    p->fd = p->d + (int)(((long)vd * reach) / 3000L);
    p->ft = ((long)reach * FLIGHT_F + 300L) / FLY_Q2;
    if (!p->ft) p->ft = 1;
  } else {
    p->fd = p->d + vd / 5;
    if (weather_now() == W_RAIN) {
      flown = reach - FLY_Q2 > SKID_Q2 ? FLY_Q2 + SKID_Q2 : reach;
      p->slid = 1;
      p->ft += (flown - FLY_Q2) * 13 / SKID_Q2;
    }
  }
  p->fx = p->side ? p->x + flown : p->x - flown;
  p->wall = flown == reach;
}

static unsigned char paper_outcome(const Paper *p, signed char r) {
  unsigned char side = p->side;
  int fx = p->fx, off, ahead;
  unsigned char ch;
  if (r < 0) return OUT_STREET;
  ch = street[side][r];
  if (ch == TILE_MAP_BRIDGE) return OUT_SPLASH;
  if (side ? fx < FENCE_R : fx > FENCE_L) return OUT_STREET;
  if (!is_house(ch)) return OUT_GARDEN;
  ahead = p->fd - door_d_q2(r);
  off = bb_abs(ahead);
  if (p->wall && !p->slid && off <= SLOT_HALF_Q2) return OUT_LETTERBOX;
  if (off <= DOOR_HALF_Q2 &&
      (p->wall || bb_abs(fx - (side ? WALL_R : WALL_L)) <= STEP_Q2))
    return OUT_DOORSTEP;
  if (!p->wall && bb_abs(fx - (side ? BOX_X_R : BOX_X_L)) <= BOX_HALF_Q2 &&
      bb_abs(ahead - BOX_D_Q2) <= BOX_HALF_Q2)
    return OUT_SAMPLE;
  return OUT_GARDEN;
}

/* Hazard h goes on to its next phase. */
static void enter(Hazard *h, unsigned char phase) {
  h->phase = phase;
  h->t = 0;
}

static void dog_fetches(int px, int pd) {
  unsigned char i;
  Hazard *h;
  for (i = 0, h = hazards; i < haz_n; ++i, ++h) {
    if (h->kind == HZ_DOG && (h->phase == PH_TELL || h->phase == PH_GO) &&
        !(h->flags & HZF_GONE) && bb_abs(h->x - px) < 360 &&
        bb_abs(h->d - pd) < 360) {
      enter(h, PH_AWAY);
      fetch_x = px;
      fetch_d = pd;
      return;
    }
  }
}

/* Take a paper out of the box to throw, if there is a free one; 0 if not. */
static Paper *new_paper(unsigned char side, unsigned char by) {
  unsigned char i;
  Paper *p;
  for (i = 0, p = paps; i < MAX_PAP; ++i, ++p) {
    if (p->active) continue;
    throw_cd[side] = THROW_GAP_F;
    p->active = 1;
    p->landed = p->t = 0;
    p->side = side;
    p->by = by;
    p->x = bike_x;
    p->d = bike_d + 40;
    bb_sfx(SFX_THROW);
    return p;
  }
  return 0;
}

static void throw_paper(unsigned char side, unsigned char by) {
  Paper *p;
  if (throw_cd[side] || (in_junction() && bb_abs(heading) > 130)) return;
  if (!papers) {
    throw_cd[side] = 25;
    call_out("NO PAPERS");
    return;
  }
  p = new_paper(side, by);
  if (!p) return;
  --papers;
  calc_flight(p);
  last_flew_q2 = p->fd - bike_d;
  push_bike(side ? -380 : 380);
  hud();
}

/* Points for a paper: the sound and the panel go with them. */
static void delivered(const Paper *p, unsigned int pts) {
  add_score(p->by, pts);
  bb_sfx(SFX_DELIVER);
  hud();
}

static void land_paper(Paper *p) {
  signed char r = row_at_q2(p->fd);
  unsigned char out = paper_outcome(p, r), *st;
  p->landed = 1;
  if (r >= 0) {
    st = &house_st[p->side][r];
    if ((out == OUT_LETTERBOX || out == OUT_DOORSTEP) &&
        (*st & (HF_SUB | HF_DONE)) == HF_SUB) {
      *st |= HF_DONE;
      if (out == OUT_LETTERBOX) {
        delivered(p, worth_pts(PTS_LBOX) * run_multiple());
        if (run_count < 250) ++run_count;
        *st = (*st & ~HF_HEARTS) | 2;
        ++tally[T_LBOX];
      } else {
        delivered(p, worth_pts(PTS_STEP) * run_multiple());
        ++tally[T_STEP];
      }
      show_door(p->side, r);
    } else if (out == OUT_SAMPLE && !(*st & (HF_SUB | HF_SAMP))) {
      *st |= HF_SAMP;
      delivered(p, worth_pts(PTS_SAMPLE));
      ++tally[T_SAMPLES];
    }
  }
  dog_fetches(p->fx, p->fd);
}

static unsigned int target_points(int x_q2) {
  int dist = bb_clamp(bb_abs(x_q2 - QUAY_MID) - 380, 0, 380);
  return (unsigned int)((dist * 450L / 380 + 75) / 50) * 50;
}

static void land_at_quay(Paper *p) {
  unsigned char k;
  Target *t;
  p->landed = 1;
  for (k = 0, t = targets; k < targ_n; ++k, ++t) {
    if (!t->hit && bb_abs(t->x - p->fx) < 60 && bb_abs(t->d - p->fd) < 60) {
      t->hit = 1;
      delivered(p, target_points(t->x));
      return;
    }
  }
}

static void update_papers(void) {
  unsigned char i;
  Paper *p;
  if (throw_cd[0]) --throw_cd[0];
  if (throw_cd[1]) --throw_cd[1];
  for (i = 0, p = paps; i < MAX_PAP; ++i, ++p) {
    if (!p->active) continue;
    ++p->t;
    if (p->landed) {
      if (p->t >= p->ft + 25) p->active = 0;
    } else if (p->t >= p->ft) {
      if (state == ST_CANAL)
        land_at_quay(p);
      else
        land_paper(p);
    }
  }
}

static unsigned char lost_one; /* a subscriber, since update_play() looked */

/* Houses left 200 px behind: a subscriber without a paper loses heart. */
static void judge_houses(void) {
  int behind = bike_d - 800;
  unsigned char s, st;
  for (; judged < ROWS && judge_d <= behind; ++judged, judge_d += LOT_Q2) {
    for (s = 0; s < 2; ++s) {
      st = house_st[s][judged];
      if ((st & (HF_SUB | HF_DONE)) == HF_SUB) {
        ++tally[T_MISSES];
        run_count = 0;
        st |= HF_SAD;
        if (st & HF_HEARTS) --st;
        if (!(st & HF_HEARTS)) {
          st &= ~HF_SUB;
          lost_one = 1;
          ++tally[T_LOST];
        }
      }
      house_st[s][judged] = st;
    }
  }
}

/* ---- hazards & traffic ---- */

/* Half the width and length of the hazard hz_solid() was last asked about. */
static int hw, hl;

static unsigned char hz_solid(const Hazard *h) {
  unsigned char kind = h->kind, phase = h->phase;
  if (h->flags & HZF_GONE) return 0;
  hw = hz_half[kind][0];
  hl = hz_half[kind][1];
  if (kind == HZ_DOG) return phase >= PH_GO && phase != PH_PAUSE;
  if (kind == HZ_CAR) {
    if (h->flags & HZF_BUS) {
      hw = 52;
      hl = 160;
    } else if (h->flags & HZF_ONCOMING || phase >= PH_PAUSE) {
      hw = 44;
      hl = 80;
    }
    return h->flags & HZF_ONCOMING || phase >= PH_GO;
  }
  return hw != 0;
}

/* How far it goes in a frame. */
static signed char vx, vd;

static void hz_velocity(const Hazard *h) {
  unsigned char kind = h->kind, phase = h->phase, right = h->side;
  int d;
  vx = vd = 0;
  if (kind == HZ_CROSSCAR) {
    vx = right ? -13 : 13;
  } else if (phase == PH_AWAY) {
    if (kind == HZ_BUS) vd = right ? 9 : -8;
    if (kind == HZ_CAR) vd = right ? 12 : -9;
  } else if (h->flags & HZF_ONCOMING) {
    if (phase) vd = -8;
  } else if (phase == PH_GO) {
    vd = hz_step[kind][right];
    if (kind == HZ_CAR) vx = right ? -5 : 5;
    if (kind == HZ_WALKER) vx = right ? -2 : 2;
    if (kind == HZ_DOG) { /* to the bike, on its side of the street */
      d =
        right ? (bike_x > 1064 ? bike_x : 1064) : (bike_x < 856 ? bike_x : 856);
      vx = bb_by_ai(7, 9, 11);
      vd = bb_by_ai(8, 10, 12);
      if (bb_abs(d - h->x) < vx * 3)
        vx = 0; /* (zigzagging it looked past a rider, and ran through) */
      else if (d < h->x)
        vx = -vx;
      if (bike_d <= h->d) vd = bike_d < h->d ? -vd : 0;
    }
  }
}

/* Until the next cyclist on a side: 1.8 or 2.8 s, longer in bad weather, and
 * 60 to 140 % of that. */
static unsigned int cycle_gap_frames(unsigned char side) {
  static const unsigned char busy[6] = {100, 100, 55, 100, 60, 80};
  unsigned int gap = (side ? 28000U : 18000U) / busy[weather_now()];
  return (unsigned int)((unsigned long)gap *
                        (60 + ((unsigned int)bb_rnd() * 81U >> 8)) / 200);
}

static void wake(Hazard *h) {
  h->flags |= HZF_AWAKE;
  if (h->kind == HZ_VAN) van = h;
  awake[awake_n++] = h;
}

/* A place for one more: a new one, or that of one left behind. */
static Hazard *free_hazard(void) {
  unsigned char i;
  Hazard *h;
  if (haz_n < MAX_HAZARDS) return &hazards[haz_n++];
  for (i = 0, h = hazards; i < MAX_HAZARDS; ++i, ++h)
    if ((h->flags & (HZF_GONE | HZF_AWAKE)) == HZF_GONE) return h;
  return 0;
}

/* Is there a rider, bus or van near d on side s? */
static unsigned char taken(unsigned char s, int d) {
  unsigned char i, kind;
  const Hazard *h;
  for (i = 0; i < awake_n; ++i) {
    h = awake[i];
    kind = h->kind;
    if (h->side == s &&
        bb_abs(h->d - d) < (hz_is_rider(kind)                  ? 120
                            : kind == HZ_BUS || kind == HZ_VAN ? 240
                                                               : 0))
      return 1;
  }
  return 0;
}

/* The lights of the side street, and its cars: the next comes when the one before it on its side is past the line. (With
 * one for each red, both were gone before a rider could be there, and riding on at red cost nothing.) */
static void cross_traffic(void) {
  unsigned char s, i;
  unsigned int t;
  Hazard *h;
  if (turned || bike_d < CROSS_D_Q2 - 2800 || bike_d > CROSS_D_Q2 + 1400) {
    light = 0;
    return;
  }
  t = ride_t % LIGHT_CYCLE;
  light = t < LIGHT_GREEN ? BB_GREEN : t < LIGHT_AMBER ? BB_YELLOW : BB_RED;
  cross_go = t >= CROSS_GO && t < CROSS_STOP;
  show_lights();
  for (s = 0; s < 2; ++s) {
    if (ride_t < cross_next[s]) continue;
    cross_next[s] = ride_t + (bb_rnd() * 3 >> 4);
    for (i = 0; i < awake_n; ++i) {
      h = awake[i];
      if (h->kind == HZ_CROSSCAR && h->side == s &&
          (s ? h->x > CURB_R + 60 : h->x < CURB_L - 60))
        break;
    }
    if (i < awake_n) continue;
    h = free_hazard();
    if (!h) return;
    init_hazard(h, HZ_CROSSCAR, s, CROSS_ROW, 0);
    wake(h);
  }
}

static void cycle_traffic(void) {
  unsigned char s;
  signed char r;
  int d;
  Hazard *h;
  for (s = 0; s < 2; ++s) {
    if (ride_t < cycle_next[s]) continue;
    cycle_next[s] = ride_t + cycle_gap_frames(s);
    d = bike_d + (s ? 1880 : 2240);
    r = row_at_q2(d);
    if (r < 0 || street[0][r] == TILE_MAP_BRIDGE || taken(s, d) ||
        (!turned && d > JD_Q2 - MOUTH_HALF_Q2))
      continue;
    h = free_hazard();
    if (!h) continue;
    init_hazard(h, HZ_CYCLIST, s, r, 0);
    h->d = d;
    h->phase = PH_GO;
    h->seg = turned;
    wake(h);
  }
}

static void end_game(void);

static void crash_bike(void) {
  state = ST_CRASH;
  run_count = 0;
  state_t = CRASH_F;
  bb_split(1, 1, BB_DARKGREY, BB_RED);
  bb_sfx(SFX_CRASH);
  hud();
}

/* Is something solid ahead, where it would be in a third of a second? Nothing drives through anything else. A car
 * backing out, or a bus leaving its stop, needs its whole way to the lane free,
 * for all its length. */
static unsigned char blocked(const Hazard *h) {
  static unsigned char i, backs, len;
  static int x, d, wide, off;
  const Hazard *o;
  backs = (h->kind == HZ_CAR || h->kind == HZ_BUS) &&
          !(h->flags & HZF_ONCOMING) && h->phase < PH_PAUSE;
  if (backs) {
    off = ((h->side ? CAR_LANE_R : CAR_LANE_L) - h->x) / 2;
    x = h->x + off;
    d = h->d;
    wide = bb_abs(off) + 52;
    len = h->kind == HZ_BUS ? 184 : 88;
  } else {
    hz_solid(h);
    i = h->kind == HZ_DOG ? 7 : 18; /* (it turns at once) */
    x = h->x + vx * i;
    d = h->d + vd * i;
    wide = hw + 8;
    len = hl + 8;
  }
  for (i = 0; i < awake_n; ++i) {
    o = awake[i];
    if (o == h || o->seg != h->seg || !hz_solid(o) ||
        bb_abs(o->d - d) >= hl + len || bb_abs(o->x - x) >= hw + wide)
      continue;
    if (backs || (vd && (vd > 0) == (o->d > h->d)) ||
        (vx && (vx > 0) == (o->x > h->x)))
      return 1;
  }
  return 0;
}

/* What a hazard does next. */
static void hz_think(Hazard *h) {
  unsigned char kind = h->kind, phase = h->phase;
  int ahead = h->d - bike_d;
  if (kind == HZ_SPRINKLER) {
    if (ahead >= 2080 || ahead <= -800) {
      h->t = 0;
      return;
    }
    if (h->t >= SPRAY_CYC_F) h->t = 0;
    h->phase = h->t < SPRAY_OFF_F                  ? PH_WAIT
               : h->t < SPRAY_OFF_F + SPRAY_HISS_F ? PH_TELL
                                                   : PH_GO;
    if (h->phase != PH_GO) h->flags &= ~HZF_TOUCHED;
  } else if (h->flags & HZF_ONCOMING) {
    if (ahead < 2480) h->phase = PH_GO;
  } else if (phase == PH_WAIT) {
    if (ahead >= hz_wake[kind] || (kind == HZ_VAN && !h->side) ||
        (kind == HZ_PIGEONS && bb_abs(h->x - bike_x) >= 360))
      return;
    enter(h,
          kind == HZ_CAR || kind == HZ_DOG || kind == HZ_BUS ? PH_TELL : PH_GO);
  } else if (phase == PH_TELL) {
    if (h->t > (kind == HZ_CAR   ? CAR_TELL_F
                : kind == HZ_DOG ? DOG_TELL_F
                                 : BUS_DWELL_F) &&
        /* (a CHILL driver lets the bike go by first) */
        (kind != HZ_CAR || bb_ai_level || ahead < -120) &&
        (kind == HZ_DOG || !blocked(h))) {
      enter(h, kind == HZ_BUS ? PH_AWAY : PH_GO);
      if (kind == HZ_DOG) bb_sfx(SFX_BARK);
    }
  } else if (kind == HZ_DOG) {
    if (phase == PH_GO && h->t > DOG_CHASE_F) enter(h, PH_HOME);
  } else if (kind == HZ_CAR) {
    if (phase == PH_GO &&
        (h->side ? h->x <= CAR_LANE_R + 16 : h->x >= CAR_LANE_L - 16))
      enter(h, PH_PAUSE);
    else if (phase == PH_PAUSE && h->t > 25 &&
             (bb_abs(h->x - bike_x) > 120 || bb_abs(ahead) > 280)) {
      vx = 0;
      vd = h->side ? 12 : -9;
      if (!blocked(h)) enter(h, PH_AWAY);
    }
  }
}

/* Does it stand still this time: at a red light, or for someone in its way? */
static unsigned char waits(const Hazard *h) {
  unsigned char kind = h->kind, i;
  int nx, ahead, to;
  const Hazard *o;
  if (kind == HZ_CROSSCAR || kind == HZ_CAR) {
    nx = bb_abs(h->x - bike_x);
    ahead = h->d - bike_d;
  }
  if (kind == HZ_CROSSCAR) {
    to = h->side ? h->x - CURB_R - 104 : CURB_L - 104 - h->x;
    if (to >= 0 && to < 40 && !cross_go) return 1;
    return speed < 200 && bb_abs(ahead) < 112 && nx < 180 &&
           (h->x > bike_x) == h->side;
  }
  if (kind == HZ_CAR && nx < 104) {
    if (h->flags & HZF_ONCOMING) {
      if (ahead >= 0 && ahead < 280) return 1;
    } else if (h->phase == PH_AWAY) {
      to = h->side ? -ahead : ahead;
      if (to > -40 && to < 400) return 1;
    }
  }
  if (!light || light == BB_GREEN || !vd || kind == HZ_DOG || kind == HZ_CART)
    return 0;
  hz_solid(h); /* (for hl) */
  to =
    vd > 0 ? CROSS_D_Q2 + 64 - hl - h->d : h->d - CROSS_D_Q2 - LOT_Q2 + 64 - hl;
  if (to >= 0 && to < 48) return 1;
  if (kind != HZ_CYCLIST) return 0;
  for (i = 0; i < awake_n; ++i) { /* behind one that waits */
    o = awake[i];
    to = vd > 0 ? o->d - h->d : h->d - o->d;
    if (to > 0 && to < 120 && o->side == h->side && o->flags & HZF_HELD &&
        o->kind == HZ_CYCLIST)
      return 1;
  }
  return 0;
}

static unsigned char detours; /* a van or the bridge is near */

/* Go up to `step` nearer to `to`. */
static int nearer(int x, int to, unsigned char step) {
  if (x < to) return x + step < to ? x + step : to;
  return x - step > to ? x - step : to;
}

/* The line of a cyclist whose lane is at `lane`. A CHILL one who has rung makes
 * way, on the kerb's side if there is room; a WICKED one coming the other way
 * does not look, and drifts toward the bike's line until he is near. */
static int minding(const Hazard *h, int lane) {
  int ahead = h->d - bike_d, d = bike_x - lane;
  if (!bb_ai_level) {
    if (!(h->flags & HZF_RANG) || ahead < -80) return lane;
    if (h->side) return d <= -44 ? lane + 20 : bike_x - 72;
    return d >= 44 ? lane - 20 : bike_x + 72;
  }
  if (h->side) return lane;
  if (h->flags & HZF_RANG || ahead < 1120) return h->x;
  /* (36 at most: further out is a bus at its stop) */
  return ahead >= 1920 ? lane : lane + (d > 36 ? 36 : d < -36 ? -36 : d);
}

/* People on wheels keep to their track, but swing round a van on it and go
 * between a bridge's rails. Tourists weave, and now and then stray far out. */
static void keep_track(Hazard *h) {
  unsigned char right = h->side, t;
  int lane = hz_x[h->kind][right], gap;
  if (h->d >= BRIDGE_ROW * LOT_Q2 && h->d < (BRIDGE_ROW + 2) * LOT_Q2) {
    lane = right ? RAIL_R - 36 : RAIL_L + 36;
  } else if (van && van->seg == h->seg && bb_abs(van->x - lane) < 40 &&
             (gap = vd > 0 ? van->d - h->d : h->d - van->d) > -200 &&
             gap < 500) { /* (from 360 it was not clear in time) */
    lane = right ? van->x - 96 : van->x + 96;
  } else if (h->kind == HZ_TOURIST) {
    if (h->t >= 230) h->t = 0;
    t = h->t;
    lane += bb_sin((unsigned char)(t << 1)) >> 2;
    gap = t < 170 ? 0 : t < 200 ? (t - 170) * 5 : (230 - t) * 5;
    lane += right ? -gap : gap;
    if (t >= 130 && t < 170) h->d -= vd * 2; /* look at that! */
  } else if (h->kind == HZ_CYCLIST && bb_ai_level != 1) {
    lane = minding(h, lane);
  }
  h->x = nearer(h->x, lane, 15);
}

/* A dog runs to the paper it saw, or home. */
static void dog_runs(Hazard *h) {
  unsigned char away = h->phase == PH_AWAY;
  int x = away ? fetch_x : hz_x[HZ_DOG][h->side];
  h->x = nearer(h->x, x, 39);
  if (away) h->d = nearer(h->d, fetch_d, 39);
  if (h->x != x || (away && (h->d != fetch_d || h->t < 40))) return;
  enter(h, away ? PH_HOME : PH_PAUSE);
}

/* It goes a step of three frames. */
static void hz_move(Hazard *h) {
  unsigned char kind = h->kind, phase = h->phase;
  hz_velocity(h);
  if (!vx && !vd && kind != HZ_DOG) return;
  if (((light || kind == HZ_CAR) && waits(h)) ||
      ((kind != HZ_DOG || phase == PH_GO) && kind != HZ_CART && blocked(h))) {
    h->flags |= HZF_HELD;
    return;
  }
  h->flags &= (unsigned char)~HZF_HELD;
  if (vx) h->x += vx * 3;
  if (vd) h->d += vd * 3;
  if (hz_is_rider(kind)) {
    if (detours || kind == HZ_TOURIST || bb_ai_level != 1 ||
        h->x != hz_x[kind][h->side])
      keep_track(h);
  } else if (kind == HZ_DOG) {
    if (phase == PH_HOME || phase == PH_AWAY) dog_runs(h);
  } else if (kind == HZ_CROSSCAR) {
    if (h->x < -200 || h->x > 2120) h->flags |= HZF_GONE;
  } else if (phase == PH_AWAY || (kind == HZ_VAN && vd)) {
    if (kind == HZ_BUS)
      h->x = nearer(h->x, h->side ? CAR_LANE_R : CAR_LANE_L, 7);
    /* none drives into the roadworks, or the statue */
    if (h->d > (h->seg ? STATUE_D_Q2 - 2 * LOT_Q2 : JD_Q2 - MOUTH_HALF_Q2))
      h->flags |= HZF_GONE;
  }
}

/* The bike is in a hazard's way: 1 if that only costs or gives something. */
static unsigned char touches(const Hazard *h) {
  unsigned char kind = h->kind;
  int nx = bb_abs(h->x - bike_x), nd = bb_abs(h->d - bike_d);
  if (kind == HZ_PUDDLE)
    return !(h->flags & HZF_TOUCHED) && nx < 80 + BIKE_HW && nd < 56 + BIKE_HL;
  if (kind == HZ_SPRINKLER)
    return h->phase == PH_GO && !(h->flags & HZF_TOUCHED) &&
           nd < 184 + BIKE_HL &&
           (h->side ? bike_x + BIKE_HW > CURB_R - 184
                    : bike_x - BIKE_HW < CURB_L + 184);
  if (kind == HZ_CART) return nx < 56 + BIKE_HW && nd < 56 + BIKE_HL;
  if (safe_t || !hz_solid(h)) return 0;
  if (nx < hw + BIKE_HW - 4 && nd < hl + BIKE_HL - 6) return 2;
  /* passengers cross the bike lane at a bus that has stopped */
  return kind == HZ_BUS && h->phase == PH_TELL && nd < 48 + BIKE_HL &&
             bb_abs(bike_x - (h->side ? BIKE_LANE_R : BIKE_LANE_L)) <
               52 + BIKE_HW
           ? 2
           : 0;
}

static unsigned char third; /* which of them go in this frame */

/* The hazards near the bike think and go every third frame, a third of them in
 * each, and one of the others is looked at: has the bike come near? */
static void update_hazards(void) {
  static unsigned char rounds;
  unsigned char i = asleep_i, touch;
  signed char away;
  int v;
  Hazard *h;
  detours = van || bb_abs(bike_d - (BRIDGE_ROW + 1) * LOT_Q2) < 2900;
  if (++asleep_i >= haz_n) asleep_i = 0;
  h = hazards + i;
  if (i < haz_n && !(h->flags & (HZF_GONE | HZF_AWAKE)) && h->seg <= turned &&
      h->d - bike_d < 3200)
    wake(h);

  if (!third--) {
    third = 2;
    ++rounds;
  }
  for (i = third; i < awake_n; i += 3) {
    h = awake[i];
    v = h->d - bike_d;
    if (v < -1000) h->flags |= HZF_GONE;
    if (h->flags & HZF_GONE) {
      h->flags = HZF_GONE;
      if (h == van) van = 0;
      awake[i] = awake[--awake_n];
      continue;
    }
    if (v > 1400 && rounds & 1 && h->kind != HZ_SPRINKLER)
      continue; /* not in sight yet: half as fast */
    h->t += 3;
    hz_think(h);
    if (h->phase || h->kind == HZ_CROSSCAR) hz_move(h);
    if (v > 480 || v < -480 || state != ST_PLAY || h->seg != turned) continue;
    if (h->kind == HZ_CYCLIST && !(h->flags & HZF_RANG) && v > 0 &&
        bb_abs(h->x - bike_x) < 112 &&
        v < (speed - hz_go[HZ_CYCLIST][h->side]) >> 1) {
      h->flags |= HZF_RANG;
      bb_sfx(SFX_RING);
    }
    touch = touches(h);
    if (touch == 2) {
      v = h->phase == PH_GO && !(h->flags & HZF_HELD) ? hz_go[h->kind][h->side]
                                                      : 0;
      if (!hz_is_rider(h->kind) || bb_abs(speed - v) >= 700) {
        crash_bike();
        return;
      }
      away = bike_x < h->x ? -1 : 1; /* a nudge from another rider */
      steer_v = away * 1400;
      bike_x += away * 12;
      speed = v > 0 ? v : 0;
      safe_t = 18;
    } else if (touch) {
      h->flags |= HZF_TOUCHED;
      if (h->kind == HZ_PUDDLE) {
        splash_t = SPLASH_F;
      } else if (h->kind == HZ_CART) {
        h->flags |= HZF_GONE;
        set_papers(papers + 10);
        call_out("+10 PAPERS");
        bb_sfx(SFX_DELIVER);
      } else if (papers) {
        --papers;
        call_out("SOGGY PAPER");
      }
      hud();
    }
  }
}

/* ---- riding, junction & canal ---- */

static unsigned char open_at_junction(int x, int d) {
  return x < CURB_R - BIKE_R_Q2 &&
         ((x > CURB_L + BIKE_R_Q2 && d < WORKS_D_Q2 - BIKE_R_Q2) ||
          (d > JD_Q2 - MOUTH_HALF_Q2 + BIKE_R_Q2 &&
           d < JD_Q2 + MOUTH_HALF_Q2 - BIKE_R_Q2));
}

static void onto_new_street(void) {
  int ox = bike_x, v = speed;
  unsigned char a = heading >> 4;
  turned = 1;
  stuck_t = 0;
  bike_x = MID_X + (bike_d - JD_Q2);
  bike_d = JD_Q2 + (MID_X - ox);
  speed = (int)(((long)v * bb_sin(a)) / 127);
  if (speed < SPEED_MIN / 2) speed = SPEED_MIN / 2;
  steer_v = (int)(((long)speed * bb_cos(a)) / 127);
  heading = 0;
}

/* Bring the speed nearer to `want`. */
static void change_speed(int want, unsigned char up, unsigned char down) {
  if (speed < want) {
    speed += up;
    if (speed > want) speed = want;
  } else {
    speed -= down;
    if (speed < want) speed = want;
  }
}

/* Which way a sine points: -1, 0 or 1. */
static signed char way(int sine) {
  return sine > 32 ? 1 : sine < -32 ? -1 : 0;
}

static void ride_junction(signed char steer, signed char pedal) {
  int step, s, c, target, nx, nd;
  unsigned char turn = 25; /* about 1.9 rad/s */

  if (steer || pedal < 0)
    stuck_t = 0;
  else if (speed < 50)
    ++stuck_t;

  if (stuck_t > ASSIST_F) { /* stuck at the works: help the bike round */
    target = bike_d <= JD_Q2 - 120 ? 0 : 1024;
    if (bike_d > JD_Q2 + MOUTH_HALF_Q2 - BIKE_R_Q2 - 32) {
      target = 0;
      bike_d -= 3;
      speed = 0;
    }
    turn = 15;
    steer = heading < target - 20 ? -1 : heading > target + 20 ? 1 : 0;
  }
  heading = bb_clamp(heading - steer * turn, -224, 1168);

  change_speed(pedal > 0 ? CRUISE : pedal < 0 ? 0 : CRUISE * 3 / 4, 18, 48);
  s = bb_sin((unsigned char)(heading >> 4));
  c = bb_cos((unsigned char)(heading >> 4));
  bike_d_rem += speed;
  step = bike_d_rem / 125;
  bike_d_rem -= step * 125;
  nx = bike_x - (step ? s * step / 127 : way(s));
  nd = bike_d + (step ? c * step / 127 : way(c));
  if (!open_at_junction(nx, nd)) {
    speed = 0;
    bike_d_rem = 0;
  } else if (step) {
    bike_x = nx;
    bike_d = nd;
  }
  if (bike_x < CURB_L - 80) onto_new_street();
}

/* Against the edge at x: bounce off it, and lose speed if it was hard. */
static void bump_edge(int x) {
  bike_x = x;
  if (bb_abs(steer_v) > 300) {
    speed = (int)(((long)speed * 85) / 100);
    if (speed < SPEED_MIN) speed = SPEED_MIN;
  }
  steer_v = -(int)(((long)steer_v * 45) / 100);
}

static void ride_bike(signed char steer, signed char pedal) {
  unsigned char quay = state == ST_CANAL, stop_red;
  static int went, went_q, went_rem;
  int want, q, before = bike_d;

  if (in_junction()) {
    ride_junction(steer, pedal);
    return;
  }
  heading = 0;

  if (steer) {
    q = steer * steer_push; /* a loaded cargo bike */
    push_bike(steer_v && (q ^ steer_v) < 0 ? steer * 44 : q);
  } else { /* the heavy front box slowly straightens up */
    if (bb_abs(steer_v) < 50)
      steer_v = 0;
    else if (steer_v)
      steer_v -= steer_v / 50;
  }
  if (steer_v) {
    bike_x_rem += steer_v;
    q = bike_x_rem / 125;
    bike_x += q;
    bike_x_rem -= q * 125;
  }
  want = quay ? QUAY_L : RIDE_L;
  if (bike_x < want) bump_edge(want);
  want = quay ? QUAY_R : RIDE_R;
  if (bike_x > want) bump_edge(want);

  stop_red = pedal < 0 && !quay && !turned && STOP_D_Q2 >= bike_d - 2 &&
             STOP_D_Q2 - bike_d < 640 && !light_is_green();
  want = stop_red                       ? 0
         : pedal < 0                    ? SPEED_MIN
         : !pedal && cruise < top_speed ? cruise
                                        : top_speed;
  change_speed(want, 12, stop_red ? 46 : 22);

  q = splash_t ? speed / 5 * 3 : speed;
  if (q != went) { /* the speed is mostly the same: divide when it changes */
    went = q;
    went_q = q / 125;
    went_rem = q - went_q * 125;
  }
  bike_d += went_q;
  bike_d_rem += went_rem;
  if (bike_d_rem >= 125) {
    bike_d_rem -= 125;
    ++bike_d;
  }
  if (stop_red && before <= STOP_D_Q2 && bike_d > STOP_D_Q2) {
    bike_d = STOP_D_Q2;
    speed = 0;
  }
}

/* ---- canal run ---- */

static void start_canal(void) {
  unsigned char i, r;
  int d = 0;
  Target *t;
  state = ST_CANAL;
  bb_music(SONG_CANAL);
  state_t = CANAL_F;
  bike_x = QUAY_MID;
  speed = CRUISE;
  bike_d = bike_x_rem = bike_d_rem = steer_v = 0;
  safe_t = 0;
  memset(paps, 0, sizeof paps);
  memset(targets, 0, sizeof targets);
  targ_n = MAX_TARGETS;
  /* Cafe tables, ships along the quay, and boats that come sailing */
  for (i = 0, t = targets; i < MAX_TARGETS; ++i, ++t) {
    if (i == 0 || i == 12 || i == FIRST_BOAT) d = 1200;
    r = bb_rnd();
    t->x = i < 12           ? 128 + r - (r >> 3)
           : i < FIRST_BOAT ? 1262
                            : 1408 + (r >> 1);
    t->d = d;
    r = bb_rnd();
    d += i < 12 ? 600 + r : i < FIRST_BOAT ? 900 + r : 1520 + r * 2;
  }
  setup_street_gfx();
}

static void canal_throw(unsigned char side, unsigned char by) {
  Paper *p = throw_cd[side] ? 0 : new_paper(side, by);
  if (!p) return;
  p->ft = FLIGHT_F;
  p->fx = bike_x + (side ? FLY_Q2 : -FLY_Q2);
  p->fd = p->d + speed / 10;
}

static void next_day(void) {
  if (day < DAYS - 1) {
    ++day;
    begin_day();
    return;
  }
  score += (unsigned long)subscribers_count() * PTS_KEPT;
  ++lives;
  state = ST_WEEK;
  state_t = TALLY_F;
  setup_street_gfx();
  card(5, 17);
  bb_text(14, 6, week > 9 ? "WEEK    DONE" : "WEEK   DONE", BB_YELLOW);
  bb_small(19, 6, week, BB_YELLOW);
  bb_text(13, 9, "   HOMES KEPT", BB_WHITE);
  bb_num(13, 9, subscribers_count(), 2, BB_WHITE);
  bb_text(17, 11, "+", BB_YELLOW);
  bb_score(18, 11, subscribers_count() * (PTS_KEPT / 10), 1, BB_YELLOW);
  bb_middle(40, 14, "A SPARE LIFE", BB_WHITE);
  bb_middle(40, 16, "THE STREETS GET BUSIER", BB_CYAN);
  bb_sfx(SFX_DELIVER);
  hud();
}

static void update_canal(void) {
  unsigned char i;
  for (i = FIRST_BOAT; i < MAX_TARGETS; ++i) targets[i].d -= 2;
  update_papers();
  if (--state_t == 0) next_day();
}

/* ---- day/game transitions ---- */

static void end_game(void) {
  state = ST_OVER;
  state_t = 0;
  cont_t = subscribers_count() ? CONT_F : 0;
  bb_music(BB_STOP);
  bb_spr_all_hide(); /* the words are read, not driven over */
  card(6, 18);
  bb_middle(40, 8, cont_t ? "GAME OVER" : "NO ONE LEFT", BB_YELLOW);
  bb_middle(40, 10, room_name[TODAY], BB_CYAN);
  bb_text(12, 12, "WEEK", BB_CYAN);
  bb_score(17, 12, week, 0, BB_WHITE);
  bb_text(20, 12, "HOMES", BB_CYAN);
  bb_score(26, 12, subscribers_count(), 0, BB_WHITE);
  bb_best(15, 14, (unsigned int)(score / 10), (unsigned int)(best / 10));
  if (score > best) best = score;
  bb_text(15, 16, cont_t ? "CONTINUE?" : "PRESS FIRE", BB_WHITE);
}

/* No subscriber missed, and some had their paper */
static unsigned char perfect(void) {
  return !tally[T_MISSES] && (tally[T_LBOX] || tally[T_STEP]);
}

static void end_day(void) {
  unsigned char s, r;
  bike_d += 1600;
  judge_houses();
  bike_d -= 1600;

  if (perfect()) score += (unsigned long)PTS_PERFECT * (day + 1);
  for (s = 0; s < 2; ++s) /* a sample wins six neighbours in ten */
    for (r = 0; r < ROWS; ++r)
      if ((house_st[s][r] & (HF_SAMP | HF_SUB)) == HF_SAMP && bb_rnd() < 154) {
        house_st[s][r] = (house_st[s][r] & ~HF_HEARTS) | HF_SUB | 2;
        ++tally[T_WON];
      }

  if (!subscribers_count()) {
    end_game();
    return;
  }
  state = ST_TALLY;
  state_t = TALLY_F;
  bb_sfx(SFX_DELIVER);
  bb_spr_all_hide();
  card(4, 20);
  bb_middle(40, 5, room_name[TODAY], BB_YELLOW);
  hud();
}

/* The day's sums, a line at a time */
static void show_tally(void) {
  static const char *const lines[6] = {
    "LETTERBOX", "DOORSTEP", "SAMPLES", "MISSED", "CANCELLED", "NEW TOMORROW"};
  static const unsigned int pts[3] = {PTS_LBOX, PTS_STEP, PTS_SAMPLE};
  unsigned char i = (TALLY_F - 12 - state_t) / 11, n;
  if (state_t == TALLY_F - 100 && perfect()) {
    bb_text(11, 19, "PERFECT DAY +", BB_YELLOW);
    bb_score(24, 19, (day + 1) * (PTS_PERFECT / 10), 1, BB_YELLOW);
  }
  if (state_t > TALLY_F - 12 || i > 5 || (TALLY_F - 12 - state_t) % 11) return;
  n = tally[i];
  bb_text(7, 7 + i * 2, lines[i], BB_WHITE);
  bb_small(n > 9 ? 22 : 23, 7 + i * 2, n, BB_WHITE);
  if (i < 3) {
    bb_text(25, 7 + i * 2, "X", BB_CYAN);
    bb_score(27, 7 + i * 2, worth_pts(pts[i]) / 10, 1, BB_CYAN);
  }
}

static void update_play(void) {
  ++ride_t;
  cycle_traffic();
  cross_traffic();
  if (safe_t) --safe_t;
  if (splash_t) --splash_t;
  update_papers();
  update_hazards();
  judge_houses();
  if (state != ST_PLAY) return;

  if ((on_bridge() &&
       (bike_x - BIKE_HW < RAIL_L || bike_x + BIKE_HW > RAIL_R)) ||
      (bb_abs(bike_x - MID_X) < STATUE_HALF_Q2 + BIKE_HW - 4 &&
       bb_abs(bike_d - STATUE_D_Q2) < STATUE_HALF_Q2 + BIKE_HL - 6))
    crash_bike();
  else if (lost_one && !subscribers_count())
    end_game();
  else if (bike_d >= END_D_Q2)
    end_day();
  lost_one = 0;
}

static void update_crash(void) {
  unsigned char i;
  Hazard *h;
  ++ride_t;
  update_hazards();
  update_papers();
  if (--state_t) return;

  bb_split(1, 1, BB_DARKGREY, BB_BLACK);
  --lives;
  hud();
  if (!lives) {
    end_game();
    return;
  }
  for (i = 0, h = hazards; i < haz_n; ++i, ++h)
    if (h->d > bike_d - 640 && h->d < bike_d + 1040 && hz_solid(h))
      h->flags |= HZF_GONE;
  bike_x = bb_abs(bike_d - STATUE_D_Q2) < 600 ? MID_X + 144 : MID_X;
  steer_v = heading = 0;
  stuck_t = 0;
  speed = CRUISE * 8 / 10;
  safe_t = SAFE_F;
  state = ST_PLAY;
}

/* ---- C64 rendering ---- */

/* A place across the street as a column of the screen: two thirds of its pixels, so a sixth of its units. */
static int across(int x) {
  static unsigned char third[240];
  unsigned char i;
  if (!third[3])
    for (i = 3; i < 240; ++i) third[i] = third[i - 3] + 1;
  if (x < 0 || x >= 1920) return -100;
  i = x >> 3;
  return i + third[i] - 12;
}

static const unsigned char hz_image[14] = {
  SPR_AUTO,    SPR_DOG,     SPR_SPRAY, SPR_CYCLIST, SPR_BUS,
  SPR_PUDDLE,  SPR_PIGEONS, SPR_STALL, SPR_STALL,   SPR_WALKER,
  SPR_CYCLIST, SPR_ACROSS,  SPR_BUS,   SPR_CYCLIST};
static const unsigned char hz_colour[14] = {
  BB_RED, BB_BROWN, BB_LIGHTBLUE, BB_PURPLE, BB_WHITE, BB_BLUE,   BB_GREY,
  BB_RED, BB_RED,   BB_PINK,      BB_ORANGE, BB_GREEN, BB_YELLOW, BB_CYAN};

static void draw_bike(void) {
  int x = across(bike_x);
  bb_spr(SLOT_BIKE_HI, two_player ? SPR_TANDEM_HI : SPR_BIKE_HI, x, BIKE_Y);
  bb_spr(SLOT_BIKE, two_player ? SPR_TANDEM : SPR_BIKE, x, BIKE_Y);
}

static void draw_sprites(void) {
  static const unsigned char slots[4] = {SLOT_HZ0, SLOT_HZ1, SLOT_HZ2,
                                         SLOT_HZ3};
  static unsigned char from;
  unsigned char i, n, img, kind, tall;
  int x, d, y;
  const Paper *p;
  const Hazard *h;

  if (!safe_t || bb_frames & 2) {
    draw_bike();
  } else {
    bb_spr_hide(SLOT_BIKE_HI);
    bb_spr_hide(SLOT_BIKE);
  }

  for (i = n = 0, p = paps; i < MAX_PAP && n < 2; ++i, ++p) {
    if (!p->active) continue;
    x = p->fx;
    d = p->fd;
    if (!p->landed) {
      x = p->x + (((x - p->x) >> 2) * p->t / p->ft << 2);
      d = p->d + (((d - p->d) >> 2) * p->t / p->ft << 2);
    }
    y = BIKE_Y - ((d - bike_d) >> 3);
    if (y >= 0 && y < 178)
      bb_spr(SLOT_PAP0 + n++,
             !p->landed && bb_frames & 4 ? SPR_PAPER_2 : SPR_PAPER, across(x),
             y);
  }
  while (n < 2) bb_spr_hide(SLOT_PAP0 + n++);

  /* With more than four in sight they take turns: each drawing goes on where
   * the last one ran out of sprites. */
  n = 0;
  if (from >= (state == ST_CANAL ? targ_n : awake_n)) from = 0;
  for (i = from, from = 0; state == ST_CANAL && i < targ_n; ++i) {
    y = BIKE_Y - ((targets[i].d - bike_d) >> 3);
    if (y < 0 || y > 176) continue;
    if (n == 4) {
      from = i;
      break;
    }
    img = targets[i].hit            ? SPR_PUDDLE
          : targets[i].x < QUAY_MID ? SPR_TABLE
                                    : SPR_BOAT;
    bb_spr_size(slots[n], 0, 0);
    bb_spr(slots[n++], img, across(targets[i].x), y);
  }
  for (; state != ST_CANAL && i < awake_n; ++i) {
    h = awake[i];
    if (h->flags & HZF_GONE || h->seg != turned) continue;
    d = h->d - bike_d;
    if (d > 1280 || d < -320) continue;
    kind = h->flags & HZF_BUS ? HZ_BUS : h->kind;
    img = hz_image[kind];
    tall = img == SPR_BUS;
    y = BIKE_Y - (d >> 3) - (tall ? 10 : 0);
    x = across(h->x);
    if (y < 0 || y > (tall ? 158 : 176) || x < -23) continue;
    if (n == 4) {
      from = i;
      break;
    }
    if (img == SPR_SPRAY && bb_frames & 4) ++img;
    if (img == SPR_CYCLIST && h->side == SIDE_L) ++img;
    bb_spr_size(slots[n], 0, tall);
    bb_spr(slots[n], img, x, y);
    bb_spr_color(slots[n++], hz_colour[kind]);
  }
  while (n < 4) bb_spr_hide(slots[n++]);
}

static void show_title(void) {
  state = ST_TITLE;
  two_player = 0; /* (one may have joined the last game) */
  bb_room(ROOM_TITLE);
  reset_route();
  bike_x = 1120;
  bike_d = 14 * LOT_Q2;
  haz_n = 0;
  show_street(8, BB_BLUE);
  draw_bike();
  bb_spr_size(SLOT_HZ0, 0, 1);
  bb_spr(SLOT_HZ0, SPR_BUS, across(CAR_LANE_L), 70);
  bb_spr(SLOT_HZ1, SPR_CYCLIST, across(BIKE_LANE_R), 92);
  bb_music(SONG_DISCO);
  if (best) {
    bb_text(1, 0, "HI", BB_YELLOW);
    bb_score(4, 0, best / 10, 1, BB_WHITE);
  }
}

static void throw_side(unsigned char side, unsigned char by) {
  if (state == ST_CANAL)
    canal_throw(side, by);
  else
    throw_paper(side, by);
}

static void ride_on(void) {
  unsigned char steer = bb_joy_now, pedal = bb_joy_now;
  if (!two_player && bb_join2()) join_tandem();
  if (two_player) {
    steer = bb_joy1_now;
    pedal = bb_joy2_now;
  }
  ride_bike(steer & BB_LEFT    ? -1
            : steer & BB_RIGHT ? 1
                               : 0,
            pedal & BB_UP     ? 1
            : pedal & BB_DOWN ? -1
                              : 0);
  scroll_street();
  if (two_player) {
    if (bb_btnp1(BB_FIRE)) throw_side(SIDE_L, 0);
    if (bb_btnp2(BB_FIRE)) throw_side(SIDE_R, 1);
  } else if (bb_btnp(BB_FIRE)) {
    throw_side(steer & BB_LEFT                         ? SIDE_L
               : steer & BB_RIGHT || state == ST_CANAL ? SIDE_R
               : bike_x < MID_X                        ? SIDE_L
                                                       : SIDE_R,
               0);
  }
  if (state == ST_CANAL)
    update_canal();
  else
    update_play();
}

/* A step for each frame that has passed, then a drawing. */
static void ride(void) {
  do ride_on();
  while ((state == ST_PLAY || state == ST_CANAL) && bb_again());
  if (state == ST_PLAY || state == ST_CANAL) street_sign();
  if (state == ST_PLAY || state == ST_CANAL || state == ST_CRASH)
    draw_sprites();
}

int main(void) {
  bb_init();
  show_title();
  for (;;) {
    bb_frame();
    switch (state) {
    case ST_TITLE:
      bb_text(16, 14, "PLAYER 2", BB_WHITE);
      bb_text(16, 16, "HOLD FIRE", BB_WHITE);
      bb_ai_choice(24);
      bb_text(15, 22, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
      if (bb_btnp(BB_FIRE)) {
        bb_player_one();
        start_game();
      }
      break;
    case ST_CARD:
      if (--state_t && (state_t >= CARD_F - 40 || !bb_btnp(BB_FIRE))) break;
      state = ST_PLAY;
      setup_street_gfx();
      call_out("GO!");
      break;
    case ST_PLAY:
    case ST_CANAL:
      ride();
      break;
    case ST_CRASH:
      do update_crash();
      while (state == ST_CRASH && bb_again());
      if (state != ST_OVER) draw_sprites();
      break;
    case ST_TALLY:
      show_tally();
      if (!--state_t) start_canal();
      break;
    case ST_WEEK:
      if (--state_t) break;
      ++week;
      day = 0;
      begin_day();
      break;
    case ST_OVER:
      if (state_t < 40) ++state_t; /* a press counts after 0.8 s */
      if (cont_t) {
        if (state_t == 40 && bb_btnp(BB_FIRE))
          begin_ride();
        else if (!--cont_t)
          show_title();
      } else if (state_t == 40 && bb_btnp(BB_FIRE)) {
        show_title();
      }
    }
  }
}
