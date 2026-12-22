/* Rounds - Copenhagen dawn paper round on a cargo bike (1P or 2P tandem).
 * Made with the breadbin Studio.
 *
 *   1P: left/right steer, up/down pedal/brake, fire throws toward held/nearest side
 *   2P tandem: port 2 steers & throws left, port 1 pedals & throws right
 *
 * Ride 46 houses from Assistens Kirkegaard to Amalienborg and Nyhavn's quay,
 * deliver papers through letterboxes, win over neighbours, and survive the week. */

#include <string.h>
#include "bb.h"
#include "assets.h"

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
#define JD_Q2          12760 /* 29 * 440 */
#define MOUTH_HALF_Q2  360   /* 90 * 4 */
#define WORKS_D_Q2     13304 /* (30 * 110 + 26) * 4 */
#define STATUE_D_Q2    18040 /* 41 * 440 */
#define STATUE_HALF_Q2 64    /* 16 * 4 */
#define END_D_Q2       19360 /* 44 * 440 */

/* speeds in 1/10 px/s */
#define SPEED_MIN   820
#define CRUISE      1320
#define SPEED_MAX   2050
#define MARKET_MAX  1480
#define STEER_V_MAX 2150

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
#define LIGHT_CYCLE 550 /* 11.0 s */
#define LIGHT_GREEN 275 /* 5.50 s */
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
#define HF_JUDGED 0x20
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

#define MAX_HAZARDS  36
#define MAX_PAP      6
#define MAX_TARGETS  20

typedef struct {
  unsigned char row;
  unsigned char side;
  unsigned char kind;
  int xpx; /* used for puddle/pigeons x */
} DayHz;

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

/* The 46-house Copenhagen route: Left side, Right side */
static const char route_str[2][ROWS + 1] = {
  "PPHhhDhhBhHCHdhHhhhH==hRdHhBhJJXHdhMhdhHAAHhPP",
  "PPhhDhhHhHdChhHBhdPP==HdhHhhHhHdhhHhhhHhAADhPP"};

static const unsigned char day_weather[7] = {
  W_CLEAR, W_CLEAR, W_WIND, W_RAIN, W_FOG, W_MARKET, W_BUNDLES};

static const char *const day_names[7] = {"MON", "TUE", "WED", "THU",
                                         "FRI", "SAT", "SUN"};

static const char *const weather_names[6] = {"DAWN", "WIND", "RAIN",
                                             "FOG ", "MRKT", "BNDL"};

/* Bus stops: (row, side) */
static const unsigned char bus_stops[5][2] = {
  {6, SIDE_R}, {14, SIDE_L}, {26, SIDE_R}, {33, SIDE_L}, {37, SIDE_R}};

/* Day hazard tables (matching blip-spec/rounds.spec) */
static const DayHz hz_mon[] = {
  {5, SIDE_L, HZ_CAR, 0},      {7, SIDE_R, HZ_PIGEONS, 232},
  {10, SIDE_R, HZ_DOG, 0},     {14, SIDE_L, HZ_CART, 0},
  {17, SIDE_R, HZ_CAR, 0},     {28, SIDE_R, HZ_PIGEONS, 260},
  {33, SIDE_L, HZ_CAR, 0},     {38, SIDE_R, HZ_BLADER, 0},
  {8, SIDE_R, HZ_CYCLIST, 0},  {17, SIDE_L, HZ_CYCLIST, 0},
  {30, SIDE_R, HZ_CYCLIST, 0}, {23, SIDE_R, HZ_TOURIST, 0}};
static const unsigned char tr_mon[] = {26, 36};

static const DayHz hz_tue[] = {
  {4, SIDE_R, HZ_CAR, 0},        {6, SIDE_L, HZ_SPRINKLER, 0},
  {13, SIDE_L, HZ_CAR, 0},       {15, SIDE_L, HZ_CART, 0},
  {16, SIDE_R, HZ_SPRINKLER, 0}, {24, SIDE_R, HZ_VAN, 0},
  {26, SIDE_L, HZ_BLADER, 0},    {31, SIDE_R, HZ_CAR, 0},
  {34, SIDE_L, HZ_SPRINKLER, 0}, {37, SIDE_L, HZ_CAR, 0},
  {7, SIDE_L, HZ_CYCLIST, 0},    {12, SIDE_R, HZ_CYCLIST, 0},
  {28, SIDE_R, HZ_CYCLIST, 0},   {36, SIDE_L, HZ_CYCLIST, 0},
  {22, SIDE_L, HZ_TOURIST, 0},   {34, SIDE_R, HZ_TOURIST, 0}};
static const unsigned char tr_tue[] = {12, 27, 38};

static const DayHz hz_wed[] = {
  {5, SIDE_L, HZ_CAR, 0},        {8, SIDE_R, HZ_BLADER, 0},
  {12, SIDE_R, HZ_PIGEONS, 250}, {16, SIDE_L, HZ_CART, 0},
  {17, SIDE_R, HZ_CAR, 0},       {23, SIDE_R, HZ_DOG, 0},
  {25, SIDE_L, HZ_VAN, 0},       {30, SIDE_R, HZ_BLADER, 0},
  {33, SIDE_L, HZ_CAR, 0},       {36, SIDE_R, HZ_SPRINKLER, 0},
  {42, SIDE_R, HZ_CAR, 0},       {6, SIDE_R, HZ_CYCLIST, 0},
  {14, SIDE_L, HZ_CYCLIST, 0},   {27, SIDE_R, HZ_CYCLIST, 0},
  {23, SIDE_R, HZ_TOURIST, 0},   {38, SIDE_L, HZ_TOURIST, 0}};
static const unsigned char tr_wed[] = {14, 26, 34};

static const DayHz hz_thu[] = {
  {4, SIDE_R, HZ_CAR, 0},      {6, SIDE_L, HZ_PUDDLE, 200},
  {9, SIDE_R, HZ_PUDDLE, 286}, {13, SIDE_L, HZ_CAR, 0},
  {16, SIDE_R, HZ_CART, 0},    {18, SIDE_R, HZ_PUDDLE, 230},
  {23, SIDE_R, HZ_CAR, 0},     {28, SIDE_L, HZ_PUDDLE, 190},
  {31, SIDE_R, HZ_CAR, 0},     {33, SIDE_R, HZ_PUDDLE, 262},
  {36, SIDE_L, HZ_BLADER, 0},  {37, SIDE_L, HZ_CAR, 0},
  {11, SIDE_R, HZ_CYCLIST, 0}, {26, SIDE_L, HZ_CYCLIST, 0}};
static const unsigned char tr_thu[] = {10, 25, 30, 38};

static const DayHz hz_fri[] = {
  {5, SIDE_L, HZ_CAR, 0},      {10, SIDE_R, HZ_CAR, 0},
  {13, SIDE_L, HZ_BLADER, 0},  {15, SIDE_L, HZ_CART, 0},
  {17, SIDE_R, HZ_CAR, 0},     {24, SIDE_L, HZ_CAR, 0},
  {26, SIDE_R, HZ_BLADER, 0},  {31, SIDE_R, HZ_CAR, 0},
  {34, SIDE_L, HZ_DOG, 0},     {38, SIDE_R, HZ_VAN, 0},
  {42, SIDE_R, HZ_CAR, 0},     {12, SIDE_R, HZ_CYCLIST, 0},
  {29, SIDE_L, HZ_CYCLIST, 0}, {24, SIDE_L, HZ_TOURIST, 0},
  {36, SIDE_R, HZ_TOURIST, 0}};
static const unsigned char tr_fri[] = {16, 27, 36};

static const DayHz hz_sat[] = {
  {4, SIDE_L, HZ_STALL, 0},      {6, SIDE_R, HZ_PIGEONS, 246},
  {7, SIDE_R, HZ_STALL, 0},      {9, SIDE_L, HZ_WALKER, 0},
  {12, SIDE_L, HZ_STALL, 0},     {14, SIDE_R, HZ_WALKER, 0},
  {16, SIDE_L, HZ_CART, 0},      {17, SIDE_R, HZ_STALL, 0},
  {19, SIDE_L, HZ_WALKER, 0},    {23, SIDE_L, HZ_STALL, 0},
  {25, SIDE_R, HZ_WALKER, 0},    {27, SIDE_R, HZ_STALL, 0},
  {28, SIDE_L, HZ_PIGEONS, 214}, {31, SIDE_L, HZ_WALKER, 0},
  {33, SIDE_R, HZ_STALL, 0},     {35, SIDE_L, HZ_STALL, 0},
  {37, SIDE_R, HZ_WALKER, 0},    {39, SIDE_L, HZ_STALL, 0},
  {10, SIDE_R, HZ_TOURIST, 0},   {22, SIDE_R, HZ_TOURIST, 0},
  {26, SIDE_L, HZ_TOURIST, 0},   {34, SIDE_R, HZ_TOURIST, 0}};

static const DayHz hz_sun[] = {
  {6, SIDE_R, HZ_BLADER, 0},   {14, SIDE_L, HZ_CART, 0},
  {17, SIDE_R, HZ_CAR, 0},     {22, SIDE_R, HZ_DOG, 0},
  {26, SIDE_L, HZ_BLADER, 0},  {30, SIDE_R, HZ_CART, 0},
  {33, SIDE_L, HZ_CAR, 0},     {36, SIDE_R, HZ_BLADER, 0},
  {5, SIDE_R, HZ_CYCLIST, 0},  {11, SIDE_L, HZ_CYCLIST, 0},
  {19, SIDE_R, HZ_CYCLIST, 0}, {28, SIDE_L, HZ_CYCLIST, 0},
  {35, SIDE_R, HZ_CYCLIST, 0}, {13, SIDE_L, HZ_TOURIST, 0},
  {23, SIDE_L, HZ_TOURIST, 0}, {31, SIDE_R, HZ_TOURIST, 0},
  {38, SIDE_R, HZ_TOURIST, 0}};
static const unsigned char tr_sun[] = {26};

static const DayHz *const day_hz_ptr[7] = {hz_mon, hz_tue, hz_wed, hz_thu,
                                           hz_fri, hz_sat, hz_sun};
static const unsigned char day_hz_len[7] = {12, 16, 16, 14, 15, 22, 17};
static const unsigned char *const day_tr_ptr[7] = {
  tr_mon, tr_tue, tr_wed, tr_thu, tr_fri, 0, tr_sun};
static const unsigned char day_tr_len[7] = {2, 3, 3, 4, 3, 0, 1};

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
static int steer_v; /* 1/10 px/s */
static int speed;   /* 1/10 px/s */
static int heading; /* 1/16 of bb_sin unit; 1024 = 90 deg left */

static unsigned int ride_t;    /* frames since day start */
static unsigned int state_t;   /* timer for current state */
static unsigned int cont_t;    /* continue offer timer (frames) */
static unsigned int stuck_t;   /* frames stuck at corner barrier */
static unsigned char safe_t;   /* invulnerability frames */
static unsigned char splash_t; /* puddle slowdown frames */
static unsigned char throw_cd[2];
static unsigned int cycle_next[2];

static unsigned char tally_lbox, tally_step, tally_misses;
static unsigned char house_st[2][ROWS];

static Hazard hazards[MAX_HAZARDS];
static unsigned char haz_n;
static Paper paps[MAX_PAP];
static Target targets[MAX_TARGETS];
static unsigned char targ_n;

/* scrolling visuals */
static int last_flew_q2;

/* ---- helpers ---- */

static unsigned char is_house_char(char c) {
  return c == 'H' || c == 'h' || c == 'D' || c == 'd';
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
  return day_weather[day];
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

static int top_speed_now(void) {
  return weather_now() == W_MARKET ? MARKET_MAX : paced(SPEED_MAX);
}

static unsigned char subscribers_count(void) {
  unsigned char s, r, n = 0;
  for (s = 0; s < 2; ++s)
    for (r = 0; r < ROWS; ++r)
      if (house_st[s][r] & HF_SUB) ++n;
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
  signed char r0 = row_at_q2(bike_d - BIKE_HL),
              r1 = row_at_q2(bike_d + BIKE_HL);
  return (r0 >= 0 && route_str[0][r0] == '=') ||
         (r1 >= 0 && route_str[0][r1] == '=');
}

static unsigned char hz_is_rider(unsigned char k) {
  return k == HZ_CYCLIST || k == HZ_TOURIST || k == HZ_BLADER;
}

static void hud(void) {
  unsigned char i, here = bike_d > 0 ? (bike_d >> 5) * 14 / (END_D_Q2 >> 5) : 0;
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_score(3, 0, score > 65535UL ? 65535U : (unsigned int)score, 0, BB_WHITE);
  if (run_multiple() > 1) {
    bb_text(10, 0, "X", BB_YELLOW);
    bb_num(11, 0, run_multiple(), 1, BB_YELLOW);
  } else {
    bb_text(10, 0, "  ", BB_BLACK);
  }
  for (i = 0; i < 3; ++i)
    bb_set_tile_col(36 + i, 0, i < lives ? TILE_HEART : 32, BB_RED);
  bb_text(1, 24, day_names[day], BB_WHITE);
  bb_set_tile_col(6, 24, TILE_PAPERS, BB_WHITE);
  bb_num(8, 24, papers, 2, papers <= 3 ? BB_RED : BB_WHITE);
  bb_set_tile_col(12, 24, TILE_HOMES, BB_RED);
  bb_num(14, 24, subscribers_count(), 2, BB_WHITE);
  for (i = 0; i < 15; ++i)
    bb_set_tile_col(22 + i, 24, i == here ? TILE_HERE : TILE_WAY,
                    i <= here ? BB_YELLOW : BB_BLUE);
}

/* ---- the street ---- */

/* It is drawn a row of tiles at a time, 64 of the ride's units each, from the lots that row lies in: 440 long, so 6 or
 * 7 rows. A side's 20 tiles are made from the wall to the middle; the right side has them the other way round. */
#define BIKE_ROW 20 /* the row the bike is on */

static unsigned char lot;   /* of the next row to come in at the top */
static unsigned int lot_at; /* how far into it */
static int next_row; /* which row that is, from the start of the street */
static unsigned char scrolls; /* steps left of moving everything down one */
static unsigned char line[20];

static unsigned char door_tile(unsigned char s, unsigned char r) {
  return house_st[s][r] & HF_DONE  ? TILE_DONE_DOOR
         : house_st[s][r] & HF_SUB ? TILE_SUB_DOOR
                                   : TILE_DOOR;
}

static void make_side(unsigned char s) {
  unsigned char k = lot_at >> 6, r = lot < ROWS ? lot : ROWS - 1, x, wall,
                c = state == ST_CANAL ? 'N' : route_str[s][r];
  if (c == 'C' || c == 'J') { /* a side street */
    memset(line, 32, sizeof line);
    if (k == 3)
      for (x = 0; x < 12; x += 3) line[x] = TILE_SIDE_DASH;
    if ((k == 0 && route_str[s][r - 1] != c) ||
        (k == 6 && route_str[s][r + 1] != c))
      line[15] = line[17] = line[19] = TILE_ZEBRA;
    line[13] = line[14] = TILE_CROSSING;
    return;
  }
  wall = TILE_WINDOW + ((lot * 3 + s * 2) & 3) * 4;
  if (c == 'N') { /* Nyhavn: houses and terraces along the water */
    memset(line, k ? wall : wall + 2, 4);
    if (k == 3) line[3] = TILE_DOOR;
    memset(line + 4, TILE_PAVE, 16);
    if (s == SIDE_R)
      for (x = 5; x < 20; ++x)
        line[x] = (x * 3 + next_row * 5) & 7 ? TILE_RIPPLE : TILE_WATER;
    line[s ? 4 : 19] = TILE_KERB;
    return;
  }
  memset(line + 13, 32, 7);
  memset(line + 7, TILE_PAVE, 5);
  line[10] = TILE_FENCE;
  line[12] = TILE_KERB;
  line[14] = TILE_LANE;
  if (k == 1) line[13] = TILE_BIKE_MARK;
  if (c == '=') {
    for (x = 0; x < 9; ++x)
      line[x] = (x * 3 + next_row * 5) & 7 ? TILE_RIPPLE : TILE_WATER;
    line[9] = TILE_RAILING;
    return;
  }
  if ((lot + s) & 1 && (k == 4 || k == 5)) {
    line[10] = k == 5 ? TILE_TREE : TILE_TREE_FOOT;
    line[11] = line[10] + 1;
  }
  if (c == 'P' || c == 'A') {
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
  if (!is_house_char(c)) { /* a shop */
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
  scrolls = 0;
  for (y = 23; y >= top; --y) draw_row(y);
}

/* The street follows the bike: a quarter of it moves down each frame. */
static void scroll_street(void) {
  if (scrolls == 0) {
    if (next_row >= (bike_d >> 6) + BIKE_ROW) return;
    scrolls = 4;
  }
  --scrolls;
  bb_scroll_down(scrolls * 6 + (scrolls == 0),
                 scrolls == 3 ? 23 : scrolls * 6 + 6);
  if (scrolls) return;
  draw_row(1);
  if ((next_row & 7) == 0) hud();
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
  unsigned char s, r;
  char c;
  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS; ++r) {
      c = route_str[s][r];
      house_st[s][r] = (c == 'H' || c == 'D') ? (HF_SUB | 2) : 2;
    }
  }
}

/* Where each kind stands on the left and right (0: the table of the day says),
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

static void load_day(void) {
  unsigned char i, s, r;
  const DayHz *dh = day_hz_ptr[day];
  const unsigned char *tr = day_tr_ptr[day];
  Hazard *h;

  haz_n = 0;
  for (i = 0; i < day_hz_len[day]; ++i, ++dh)
    init_hazard(&hazards[haz_n++], dh->kind, dh->side, dh->row, dh->xpx);
  for (i = 0; i < day_tr_len[day]; ++i) {
    h = init_hazard(&hazards[haz_n++], HZ_CAR, SIDE_L, tr[i], 0);
    h->x = CAR_LANE_L;
    h->d = door_d_q2(tr[i]);
    h->flags = tr[i] & 1 ? HZF_ONCOMING : HZF_ONCOMING | HZF_BUS;
  }
  for (i = 0; i < 5; ++i)
    init_hazard(&hazards[haz_n++], HZ_BUS, bus_stops[i][1], bus_stops[i][0], 0);

  memset(paps, 0, sizeof paps);
  bike_x = BIKE_LANE_R;
  bike_d = LOT_Q2 + (LOT_Q2 / 5); /* 1.2 * LOT */
  speed = CRUISE;
  bike_x_rem = bike_d_rem = steer_v = heading = 0;
  safe_t = splash_t = turned = throw_cd[0] = throw_cd[1] = 0;
  stuck_t = ride_t = cycle_next[0] = cycle_next[1] = 0;

  for (s = 0; s < 2; ++s)
    for (r = 0; r < ROWS; ++r) house_st[s][r] &= HF_HEARTS | HF_SUB;
}

/* Show the street from line `top` down, under a sky of this colour. */
static void show_street(unsigned char top, unsigned char sky) {
  bb_spr_all_hide();
  draw_street(top);
  bb_split_text(0, 0, sky, BB_BLACK);
  bb_split_mc(1, top, BB_DARKGREY, BB_BLACK, BB_LIGHTGREY, BB_ORANGE);
  bb_split_text(2, 24, BB_BLACK, BB_BLACK);
  bb_splits_on(3);
}

static void setup_street_gfx(void) {
  bb_cls(32, BB_BLACK);
  show_street(1, BB_BLACK);
  hud();
}

static void set_papers(unsigned char n) {
  papers = n > MAX_PAPERS ? MAX_PAPERS : n;
}

static void begin_day(void) {
  load_day();
  set_papers(subscribers_count() + (weather_now() == W_BUNDLES ? 3 : 8));
  tally_lbox = tally_step = tally_misses = 0;
  state = ST_CARD;
  state_t = CARD_F;
  setup_street_gfx();
  bb_music(day % 3);
  bb_text(16, 11, day_names[day], BB_YELLOW);
  bb_text(16, 13, weather_names[weather_now()], BB_WHITE);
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
  bb_sfx(SFX_DELIVER);
}

static void push_bike(int v) {
  steer_v += v;
  if (steer_v > STEER_V_MAX) steer_v = STEER_V_MAX;
  if (steer_v < -STEER_V_MAX) steer_v = -STEER_V_MAX;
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
  char ch;
  if (r < 0) return OUT_STREET;
  ch = route_str[side][r];
  if (ch == '=') return OUT_SPLASH;
  if (side ? fx < FENCE_R : fx > FENCE_L) return OUT_STREET;
  if (!is_house_char(ch)) return OUT_GARDEN;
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
        ++tally_lbox;
      } else {
        delivered(p, worth_pts(PTS_STEP) * run_multiple());
        ++tally_step;
      }
      show_door(p->side, r);
    } else if (out == OUT_SAMPLE && !(*st & (HF_SUB | HF_SAMP))) {
      *st |= HF_SAMP;
      delivered(p, worth_pts(PTS_SAMPLE));
    }
  }
  dog_fetches(p->fx, p->fd);
}

static unsigned int target_points(int x_q2) {
  int dist = bb_abs(x_q2 - QUAY_MID) - 380;
  if (dist < 0) dist = 0;
  if (dist > 380) dist = 380;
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

/* Houses left 200 px behind: a subscriber without a paper loses heart. */
static void judge_houses(void) {
  int behind = bike_d - 800;
  unsigned char s, r, st;
  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS && door_d_q2(r) <= behind; ++r) {
      st = house_st[s][r];
      if (st & HF_JUDGED) continue;
      if ((st & (HF_SUB | HF_DONE)) == HF_SUB) {
        ++tally_misses;
        run_count = 0;
        st |= HF_SAD;
        if (st & HF_HEARTS) --st;
        if (!(st & HF_HEARTS)) st &= ~HF_SUB;
      }
      house_st[s][r] = st | HF_JUDGED;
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
  if (kind == HZ_DOG) return phase >= PH_GO;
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

/* Its velocity in 1/10 px/s. */
static int vx, vd;

static void hz_velocity(const Hazard *h) {
  unsigned char kind = h->kind, phase = h->phase, right = h->side;
  int d;
  vx = vd = 0;
  if (kind == HZ_CROSSCAR) {
    vx = right ? -1700 : 1700;
  } else if (phase == PH_AWAY) {
    if (kind == HZ_BUS) vd = right ? 1200 : -1000;
    if (kind == HZ_CAR) vd = right ? 1600 : -1200;
  } else if (h->flags & HZF_ONCOMING) {
    if (phase) vd = -1100;
  } else if (phase == PH_GO) {
    vd = hz_go[kind][right];
    if (kind == HZ_CAR) vx = right ? -650 : 650;
    if (kind == HZ_WALKER) vx = right ? -340 : 340;
    if (kind == HZ_DOG) { /* to the bike, on its side of the street */
      d =
        right ? (bike_x > 1064 ? bike_x : 1064) : (bike_x < 856 ? bike_x : 856);
      if (d != h->x) vx = d > h->x ? 1200 : -1200;
      if (bike_d != h->d) vd = bike_d > h->d ? 1350 : -1350;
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
    if (haz_n >= MAX_HAZARDS || r < 0 || route_str[0][r] == '=' ||
        (!turned && d > JD_Q2 - MOUTH_HALF_Q2))
      continue;
    h = init_hazard(&hazards[haz_n++], HZ_CYCLIST, s, r, 0);
    h->d = d;
    h->phase = PH_GO;
    h->seg = turned;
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
                                 : BUS_DWELL_F))
      enter(h, kind == HZ_BUS ? PH_AWAY : PH_GO);
  } else if (kind == HZ_DOG) {
    if (phase == PH_GO && h->t > DOG_CHASE_F) enter(h, PH_HOME);
  } else if (kind == HZ_CAR) {
    if (phase == PH_GO &&
        (h->side ? h->x <= CAR_LANE_R + 11 : h->x >= CAR_LANE_L - 11))
      enter(h, PH_PAUSE);
    else if (phase == PH_PAUSE && h->t > 25)
      enter(h, PH_AWAY);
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

static void update_hazards(void) {
  unsigned char i, touch;
  signed char away;
  Hazard *h;
  for (i = 0, h = hazards; i < haz_n; ++i, ++h) {
    if (h->flags & HZF_GONE || h->seg > turned) continue;
    ++h->t;
    hz_think(h);
    hz_velocity(h);
    if (vx) h->x += vx / 125;
    if (vd) h->d += vd / 125;
    if (h->d < bike_d - 2400) {
      h->flags |= HZF_GONE;
      continue;
    }

    if (state != ST_PLAY || h->seg != turned) continue;
    touch = touches(h);
    if (touch == 2) {
      if (!hz_is_rider(h->kind) || bb_abs(speed - vd) >= 700) {
        crash_bike();
        return;
      }
      away = bike_x < h->x ? -1 : 1; /* a nudge from another rider */
      steer_v = away * 1400;
      bike_x += away * 12;
      speed = vd > 0 ? vd : 0;
      safe_t = 18;
    } else if (touch) {
      h->flags |= HZF_TOUCHED;
      if (h->kind == HZ_PUDDLE) {
        splash_t = SPLASH_F;
      } else if (h->kind == HZ_CART) {
        h->flags |= HZF_GONE;
        set_papers(papers + 10);
        bb_sfx(SFX_DELIVER);
      } else if (papers) {
        --papers;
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
  heading -= steer * turn;
  if (heading < -224) heading = -224;
  if (heading > 1168) heading = 1168;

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
  int want, q, before = bike_d;

  if (in_junction()) {
    ride_junction(steer, pedal);
    return;
  }
  heading = 0;

  if (steer) {
    q = steer * 30; /* a loaded cargo bike */
    push_bike(steer_v && (q ^ steer_v) < 0 ? steer * 44 : q);
  } else { /* the heavy front box slowly straightens up */
    steer_v = (int)(((long)steer_v * 98) / 100);
    if (bb_abs(steer_v) < 15) steer_v = 0;
  }
  bike_x_rem += steer_v;
  q = bike_x_rem / 125;
  bike_x += q;
  bike_x_rem -= q * 125;
  if (bike_x < (quay ? QUAY_L : RIDE_L))
    bump_edge(quay ? QUAY_L : RIDE_L);
  else if (bike_x > (quay ? QUAY_R : RIDE_R))
    bump_edge(quay ? QUAY_R : RIDE_R);

  stop_red = pedal < 0 && !quay && !turned && STOP_D_Q2 >= bike_d - 2 &&
             STOP_D_Q2 - bike_d < 640 && !light_is_green();
  want = top_speed_now();
  if (stop_red) {
    want = 0;
  } else if (pedal < 0) {
    want = SPEED_MIN;
  } else if (!pedal) {
    q = paced(CRUISE);
    if (q < want) want = q;
  }
  change_speed(want, stop_red ? 46 : 12, stop_red ? 46 : 22);

  bike_d_rem += splash_t ? (int)(((long)speed * 6) / 10) : speed;
  q = bike_d_rem / 125;
  bike_d += q;
  bike_d_rem -= q * 125;
  if (stop_red && before <= STOP_D_Q2 && bike_d > STOP_D_Q2) {
    bike_d = STOP_D_Q2;
    speed = 0;
  }
}

/* ---- canal run ---- */

static void start_canal(void) {
  unsigned char i;
  Target *t;
  state = ST_CANAL;
  state_t = CANAL_F;
  bike_x = QUAY_MID;
  speed = CRUISE;
  bike_d = bike_x_rem = bike_d_rem = steer_v = 0;
  memset(paps, 0, sizeof paps);
  memset(targets, 0, sizeof targets);
  targ_n = MAX_TARGETS;
  for (i = 0, t = targets; i < MAX_TARGETS; ++i, ++t) {
    t->x = i & 1 ? 1280 : 240; /* boats and cafe tables */
    t->d = 1200 + i * 480;
  }
  setup_street_gfx();
  bb_text(8, 1, "NYHAVN QUAY", BB_BLACK);
}

static void canal_throw(unsigned char side, unsigned char by) {
  Paper *p = throw_cd[side] ? 0 : new_paper(side, by);
  if (!p) return;
  p->ft = FLIGHT_F;
  p->fx = bike_x + (side ? FLY_Q2 : -FLY_Q2);
  p->fd = p->d + speed / 10;
}

static void next_day(void) {
  if (day < 6) {
    ++day;
    begin_day();
    return;
  }
  score += (unsigned long)subscribers_count() * PTS_KEPT;
  ++lives;
  state = ST_WEEK;
  state_t = TALLY_F;
  bb_text(13, 12, "WEEK COMPLETE!", BB_YELLOW);
  bb_sfx(SFX_DELIVER);
  hud();
}

static void update_canal(void) {
  update_papers();
  if (--state_t == 0) next_day();
}

/* ---- day/game transitions ---- */

static void end_game(void) {
  if (score > best) best = score;
  state = ST_OVER;
  state_t = 0;
  cont_t = subscribers_count() ? CONT_F : 0;
  bb_music(BB_STOP);
  bb_text(15, 11, "GAME OVER", BB_RED);
  bb_text(15, 13, cont_t ? " CONTINUE" : "PRESS FIRE", BB_WHITE);
}

static void end_day(void) {
  unsigned char s, r;
  bike_d += 1600;
  judge_houses();
  bike_d -= 1600;

  if (!tally_misses && (tally_lbox || tally_step))
    score += (unsigned long)PTS_PERFECT * (day + 1);
  for (s = 0; s < 2; ++s) /* a sample wins six neighbours in ten */
    for (r = 0; r < ROWS; ++r)
      if ((house_st[s][r] & (HF_SAMP | HF_SUB)) == HF_SAMP && bb_rnd() < 154)
        house_st[s][r] = (house_st[s][r] & ~HF_HEARTS) | HF_SUB | 2;

  if (!subscribers_count()) {
    end_game();
    return;
  }
  state = ST_TALLY;
  state_t = TALLY_F;
  bb_sfx(SFX_DELIVER);
  bb_text(13, 12, "DAY COMPLETE!", BB_YELLOW);
  hud();
}

static void update_play(void) {
  ++ride_t;
  cycle_traffic();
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
  else if (!subscribers_count())
    end_game();
  else if (bike_d >= END_D_Q2)
    end_day();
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
  bb_spr(SLOT_BIKE_HI, SPR_BIKE_HI, x, BIKE_Y);
  bb_spr(SLOT_BIKE, SPR_BIKE, x, BIKE_Y);
}

static void draw_sprites(void) {
  static const unsigned char slots[4] = {SLOT_HZ0, SLOT_HZ1, SLOT_HZ2,
                                         SLOT_HZ3};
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
      x = p->x + (int)((long)(x - p->x) * p->t / p->ft);
      d = p->d + (int)((long)(d - p->d) * p->t / p->ft);
    }
    y = BIKE_Y - ((d - bike_d) >> 3);
    if (y >= 0 && y < 178)
      bb_spr(SLOT_PAP0 + n++,
             !p->landed && bb_frames & 4 ? SPR_PAPER_2 : SPR_PAPER, across(x),
             y);
  }
  while (n < 2) bb_spr_hide(SLOT_PAP0 + n++);

  n = 0;
  for (i = 0; state == ST_CANAL && i < targ_n && n < 4; ++i) {
    y = BIKE_Y - ((targets[i].d - bike_d) >> 3);
    if (y < 0 || y > 176) continue;
    img = targets[i].hit            ? SPR_PUDDLE
          : targets[i].x < QUAY_MID ? SPR_TABLE
                                    : SPR_BOAT;
    bb_spr_size(slots[n], 0, 0);
    bb_spr(slots[n++], img, across(targets[i].x), y);
  }
  for (i = 0, h = hazards; state != ST_CANAL && i < haz_n && n < 4; ++i, ++h) {
    if (h->flags & HZF_GONE || h->seg != turned) continue;
    d = h->d - bike_d;
    if (d > 1280 || d < -320) continue;
    kind = h->flags & HZF_BUS ? HZ_BUS : h->kind;
    img = hz_image[kind];
    tall = img == SPR_BUS;
    y = BIKE_Y - (d >> 3) - (tall ? 10 : 0);
    x = across(h->x);
    if (y < 0 || y > (tall ? 158 : 176) || x < -23) continue;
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
  bb_music(SONG_DAWN);
  if (best) {
    bb_text(1, 0, "HI", BB_YELLOW);
    bb_num32(4, 0, best, 5, BB_WHITE);
  }
}

static void throw_side(unsigned char side, unsigned char by) {
  if (state == ST_CANAL)
    canal_throw(side, by);
  else
    throw_paper(side, by);
}

static void ride(void) {
  unsigned char steer = bb_joy_now, pedal = bb_joy_now;
  if (!two_player && bb_btnp2(BB_FIRE)) join_tandem();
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
  draw_sprites();
}

int main(void) {
  bb_init();
  show_title();
  for (;;) {
    bb_frame();
    switch (state) {
    case ST_TITLE:
      if (bb_btnp(BB_UP | BB_DOWN)) {
        two_player ^= 1;
        bb_sfx(SFX_THROW);
      }
      bb_text(16, 14, "1P SOLO  ", two_player ? BB_WHITE : BB_YELLOW);
      bb_text(16, 16, "2P TANDEM", two_player ? BB_YELLOW : BB_WHITE);
      bb_text(15, 22, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
      if (bb_btnp(BB_FIRE)) start_game();
      break;
    case ST_CARD:
      if (--state_t && (state_t >= CARD_F - 40 || !bb_btnp(BB_FIRE))) break;
      state = ST_PLAY;
      setup_street_gfx();
      break;
    case ST_PLAY:
    case ST_CANAL:
      ride();
      break;
    case ST_CRASH:
      update_crash();
      draw_sprites();
      break;
    case ST_TALLY:
      if (!--state_t) start_canal();
      break;
    case ST_WEEK:
      if (--state_t) break;
      ++week;
      day = 0;
      begin_day();
      break;
    case ST_OVER:
      if (state_t < 25) ++state_t;
      if (cont_t) {
        if (bb_btnp(BB_FIRE))
          begin_ride();
        else if (!--cont_t)
          bb_text(15, 13, "PRESS FIRE", BB_WHITE);
      } else if (state_t == 25 && bb_btnp(BB_FIRE)) {
        show_title();
      }
    }
  }
}
