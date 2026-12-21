/* Rounds - Copenhagen dawn paper round on a cargo bike (1P or 2P tandem).
 * Made with the breadbin Studio.
 *
 *   1P: left/right steer, up/down pedal/brake, fire throws toward held/nearest side
 *   2P tandem: port 2 steers & throws left, port 1 pedals & throws right
 *
 * Ride 46 houses from Assistens Kirkegaard to Amalienborg and Nyhavn's quay,
 * deliver papers through letterboxes, win over neighbours, and survive the week. */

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
#define JUNCTION_ROW   11
#define STOP_D_Q2      4824 /* (11*110 + 16 - 18 - 2) * 4 */
#define TURN_ROW       28
#define NEW_STREET_ROW 30
#define JD_Q2          12760 /* 29 * 440 */
#define MOUTH_HALF_Q2  360   /* 90 * 4 */
#define WORKS_D_Q2     13304 /* (30 * 110 + 26) * 4 */
#define STATUE_ROW     41
#define STATUE_D_Q2    18040 /* 41 * 440 */
#define STATUE_HALF_Q2 64    /* 16 * 4 */
#define END_D_Q2       19360 /* 44 * 440 */

/* speeds in 1/10 px/s */
#define SPEED_MIN   820
#define CRUISE      1320
#define SPEED_MAX   2050
#define MARKET_MAX  1480
#define STEER_V_MAX 2150
#define STEER_ACC   2100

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
#define LIGHT_AMBER 335 /* 6.70 s */
#define ASSIST_F    150 /* 3.00 s */

/* hazard timing in frames */
#define CAR_TELL_F   60  /* 1.20 s */
#define DOG_TELL_F   45  /* 0.90 s */
#define DOG_CHASE_F  130 /* 2.60 s */
#define SPRAY_OFF_F  80  /* 1.60 s */
#define SPRAY_HISS_F 45  /* 0.90 s */
#define SPRAY_GO_F   90  /* 1.80 s */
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
#define HZF_HELD     0x10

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
  int home;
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
static unsigned int cross_next[2];

static unsigned char tally_lbox, tally_step, tally_misses, tally_lost,
  tally_won;
static unsigned char house_st[2][ROWS];

static Hazard hazards[MAX_HAZARDS];
static unsigned char haz_n;
static Paper paps[MAX_PAP];
static Target targets[MAX_TARGETS];
static unsigned char targ_n;

/* scrolling visuals */
static int scroll_d;
static unsigned char row_cnt;
static unsigned char last_flew_valid;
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
  unsigned char p =
    (unsigned char)(10 + (week > 1 ? (week - 1 > 4 ? 4 : week - 1) : 0));
  return p;
}

static int top_speed_now(void) {
  unsigned char p;
  if (weather_now() == W_MARKET) return MARKET_MAX;
  p = pace_10();
  if (p > 12) p = 12;
  return (int)(((long)SPEED_MAX * p) / 10);
}

static unsigned char subscribers_count(void) {
  unsigned char s, r, n = 0;
  for (s = 0; s < 2; ++s)
    for (r = 0; r < ROWS; ++r)
      if (house_st[s][r] & HF_SUB) ++n;
  return n;
}

static unsigned char run_multiple(void) {
  unsigned char m = (unsigned char)(1 + run_count / 3);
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
  signed char r0 = row_at_q2(bike_d - BIKE_HL);
  signed char r1 = row_at_q2(bike_d + BIKE_HL);
  if (r0 >= 0 && route_str[0][r0] == '=') return 1;
  if (r1 >= 0 && route_str[0][r1] == '=') return 1;
  return 0;
}

static unsigned char hz_is_rider(unsigned char k) {
  return k == HZ_CYCLIST || k == HZ_TOURIST || k == HZ_BLADER;
}

static void hud(void) {
  unsigned int sc = score > 65535UL ? 65535U : (unsigned int)score;
  unsigned char i, prog;
  /* Top bar (row 0): gold coin + score on left, 3 red hearts on right */
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_num(3, 0, sc, 5, BB_WHITE);
  if (run_multiple() > 1) {
    bb_text(10, 0, "X", BB_YELLOW);
    bb_num(11, 0, run_multiple(), 1, BB_YELLOW);
  } else {
    bb_text(10, 0, "  ", BB_BLACK);
  }
  for (i = 0; i < 3; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, i < lives ? TILE_HEART : 32,
                    i < lives ? BB_RED : BB_BLACK);
  }
  /* Bottom bar (row 24): day, papers, subscribers, route progress gauge */
  bb_text(1, 24, day_names[day], BB_LIGHTGREY);
  bb_text(6, 24, "P", BB_WHITE);
  bb_num(8, 24, papers, 2, papers <= 3 ? BB_RED : BB_WHITE);
  bb_text(12, 24, "H", BB_ORANGE);
  bb_num(14, 24, subscribers_count(), 2, BB_WHITE);
  prog = (unsigned char)((
    bike_d > 0 ? (unsigned long)bike_d * 14UL / (unsigned long)END_D_Q2 : 0UL));
  if (prog > 14) prog = 14;
  for (i = 0; i < 14; ++i) {
    BB_SCREEN[24 * 40 + 19 + i] = (i == prog) ? 42 : 45;
    BB_COLOR[24 * 40 + 19 + i] = (i <= prog) ? BB_ORANGE : BB_DARKGREY;
  }
}

static void put_row1(unsigned char x, unsigned char t) {
  BB_SCREEN[40 + x] = t;
  BB_COLOR[40 + x] = bb_tile_color[t];
}

static void draw_top_street(int top_d) {
  unsigned char x, s, tile_l, tile_r, wall_l, wall_r, is_cross;
  signed char r = row_at_q2(top_d);
  char cl, cr;
  ++row_cnt;
  cl = (r >= 0) ? route_str[0][r] : 'P';
  cr = (r >= 0) ? route_str[1][r] : 'P';
  wall_l = (row_cnt >> 2) % 3 == 0   ? TILE_HOUSE
           : (row_cnt >> 2) % 3 == 1 ? TILE_OCHRE
                                     : TILE_CREAM;
  wall_r = ((row_cnt + 2) >> 2) % 3 == 0   ? TILE_OCHRE
           : ((row_cnt + 2) >> 2) % 3 == 1 ? TILE_CREAM
                                           : TILE_HOUSE;
  is_cross = (row_cnt % 14 == 0);

  for (x = 0; x < 6; ++x) {
    if (cl == '=')
      put_row1(x, 32);
    else if (cl == 'P')
      put_row1(x, (x == 2 && (row_cnt & 1)) ? TILE_TREE : TILE_LAWN);
    else
      put_row1(x, (x == 2 || x == 4) && (row_cnt & 1) ? TILE_WIN : wall_l);
  }
  for (x = 6; x < 34; ++x) put_row1(x, 32);
  for (x = 34; x < 40; ++x) {
    if (cr == '=')
      put_row1(x, 32);
    else if (cr == 'P')
      put_row1(x, (x == 37 && (row_cnt & 1)) ? TILE_TREE : TILE_LAWN);
    else
      put_row1(x, (x == 35 || x == 37) && (row_cnt & 1) ? TILE_WIN : wall_r);
  }

  /* Wide light-grey Copenhagen pavements + curb street trees + kerbs */
  put_row1(6, TILE_CURB);
  put_row1(7, TILE_CURB);
  put_row1(8, (row_cnt % 5 == 0) ? TILE_TREE : TILE_CURB);
  put_row1(9, TILE_KERB_L);
  put_row1(30, TILE_KERB_R);
  put_row1(31, (row_cnt % 5 == 2) ? TILE_TREE : TILE_CURB);
  put_row1(32, TILE_CURB);
  put_row1(33, TILE_CURB);

  /* Cycle lanes, crosswalks & road dashes */
  put_row1(11, TILE_LANE_L);
  put_row1(28, TILE_LANE_R);
  if (is_cross) {
    put_row1(10, TILE_CROSSING);
    put_row1(29, TILE_CROSSING);
    for (x = 12; x <= 27; ++x)
      if (x & 1) put_row1(x, TILE_ZEBRA);
  } else {
    put_row1(15, TILE_ASPHALT);
    put_row1(24, TILE_ASPHALT);
    if (row_cnt & 1) put_row1(20, TILE_DASH);
  }

  if (r >= 0 && (row_cnt & 3) == 0) {
    for (s = 0; s < 2; ++s) {
      char ch = (s == 0) ? cl : cr;
      if (is_house_char(ch)) {
        if (house_st[s][r] & HF_DONE)
          tile_l = TILE_DONE_DOOR;
        else if (house_st[s][r] & HF_SUB)
          tile_l = TILE_SUB_DOOR;
        else
          tile_l = TILE_DOOR;
        tile_r = (s == 0) ? 5 : 34;
        put_row1(tile_r, tile_l);
      }
    }
  }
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

static void init_hazard(Hazard *h, unsigned char kind, unsigned char side,
                        unsigned char row, int xpx) {
  int d = door_d_q2(row);
  int x;
  if (kind == HZ_CAR) {
    x = (side == SIDE_L) ? (108 * 4) : (372 * 4);
    d += 30 * 4;
  } else if (kind == HZ_DOG) {
    x = (side == SIDE_L) ? (BOX_X_L + 16) : (BOX_X_R - 16);
    d -= 30 * 4;
  } else if (kind == HZ_SPRINKLER) {
    x = (side == SIDE_L) ? (112 * 4) : (368 * 4);
    d -= 34 * 4;
  } else if (kind == HZ_BLADER || kind == HZ_CART || kind == HZ_CYCLIST ||
             kind == HZ_TOURIST) {
    x = (side == SIDE_L) ? BIKE_LANE_L : BIKE_LANE_R;
  } else if (kind == HZ_VAN) {
    x = (side == SIDE_L) ? BIKE_LANE_L : CAR_LANE_R;
  } else if (kind == HZ_PUDDLE || kind == HZ_PIGEONS) {
    x = xpx * 4;
  } else if (kind == HZ_STALL) {
    x = (side == SIDE_L) ? CURB_L : CURB_R;
  } else if (kind == HZ_CROSSCAR) {
    x = (side == SIDE_L) ? (-40 * 4) : (520 * 4);
    d = (int)row * LOT_Q2 + ((side == SIDE_L) ? (35 * 4) : (75 * 4));
  } else if (kind == HZ_BUS) {
    x = (side == SIDE_L) ? (CURB_L + 168) : (CURB_R - 168);
  } else { /* HZ_WALKER */
    x = (side == SIDE_L) ? (140 * 4) : (340 * 4);
  }
  h->kind = kind;
  h->side = side;
  h->phase = PH_WAIT;
  h->flags = 0;
  h->seg = (d >= NEW_STREET_ROW * LOT_Q2) ? 1 : 0;
  h->x = x;
  h->d = d;
  h->home = x;
  h->t = 0;
}

static void load_day(void) {
  unsigned char i, s, r, n;
  const DayHz *dh = day_hz_ptr[day];
  const unsigned char *tr = day_tr_ptr[day];
  haz_n = 0;

  n = day_hz_len[day];
  for (i = 0; i < n && haz_n < MAX_HAZARDS; ++i) {
    init_hazard(&hazards[haz_n++], dh[i].kind, dh[i].side, dh[i].row,
                dh[i].xpx);
  }
  n = day_tr_len[day];
  for (i = 0; i < n && haz_n < MAX_HAZARDS; ++i) {
    init_hazard(&hazards[haz_n], HZ_CAR, SIDE_L, tr[i], 0);
    hazards[haz_n].x = CAR_LANE_L;
    hazards[haz_n].home = CAR_LANE_L;
    hazards[haz_n].d = door_d_q2(tr[i]);
    hazards[haz_n].flags = HZF_ONCOMING | ((tr[i] & 1) ? 0 : HZF_BUS);
    ++haz_n;
  }
  for (i = 0; i < 5 && haz_n < MAX_HAZARDS; ++i) {
    init_hazard(&hazards[haz_n++], HZ_BUS, bus_stops[i][1], bus_stops[i][0], 0);
  }

  for (i = 0; i < MAX_PAP; ++i) paps[i].active = 0;
  bike_x = BIKE_LANE_R;
  bike_d = LOT_Q2 + (LOT_Q2 / 5); /* 1.2 * LOT */
  bike_x_rem = 0;
  bike_d_rem = 0;
  steer_v = 0;
  speed = CRUISE;
  heading = 0;
  safe_t = 0;
  splash_t = 0;
  stuck_t = 0;
  ride_t = 0;
  turned = 0;
  throw_cd[0] = throw_cd[1] = 0;
  cycle_next[0] = cycle_next[1] = 0;
  cross_next[0] = cross_next[1] = 0;
  scroll_d = bike_d;
  row_cnt = 0;

  for (s = 0; s < 2; ++s)
    for (r = 0; r < ROWS; ++r)
      house_st[s][r] &=
        (unsigned char)~(HF_DONE | HF_SAMP | HF_JUDGED | HF_SAD);
}

static void setup_street_gfx(void) {
  bb_spr_all_hide();
  bb_room(ROOM_STREET);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, BB_DARKGREY, BB_BLACK, BB_GREY, BB_LIGHTGREY);
  bb_split(2, 24, BB_BLACK, BB_BLACK);
  bb_splits_on(3);
  hud();
}

static void begin_day(void) {
  unsigned char subs = subscribers_count();
  unsigned char extra = (weather_now() == W_BUNDLES) ? 3 : 8;
  load_day();
  papers = (unsigned char)(subs + extra);
  if (papers > MAX_PAPERS) papers = MAX_PAPERS;
  tally_lbox = tally_step = tally_misses = tally_lost = tally_won = 0;
  state = ST_CARD;
  state_t = CARD_F;
  setup_street_gfx();
  bb_music((unsigned char)(day % 3));
  bb_text(12, 11, day_names[day], BB_YELLOW);
  bb_text(16, 11, weather_names[weather_now()], BB_WHITE);
}

static void start_game(unsigned char two) {
  score = 0;
  score2 = 0;
  lives = START_LIVES;
  run_count = 0;
  two_player = two;
  week = 1;
  day = 0;
  reset_route();
  begin_day();
}

static void join_tandem(void) {
  if (two_player) return;
  two_player = 1;
  bb_sfx(SFX_DELIVER);
}

/* ---- papers & throwing ---- */

static void calc_flight(int x, int d, int spd, unsigned char side, int wind,
                        unsigned char rain, int *fx, int *fd,
                        unsigned char *wall, unsigned char *slid,
                        unsigned char *ft) {
  int vd = (spd / 2) + wind; /* 1/10 px/s */
  int w = (side == SIDE_L) ? WALL_L : WALL_R;
  int reach = (side == SIDE_L) ? (x - w) : (w - x);
  int lx, ld, slide;
  if (reach < 0) reach = 0;
  if (reach <= FLY_Q2) {
    *fx = w;
    *fd = d + (int)(((long)vd * reach) / 3000L);
    *wall = 1;
    *slid = 0;
    *ft = (unsigned char)(((long)reach * FLIGHT_F + 300L) / FLY_Q2);
    if (*ft < 1) *ft = 1;
    return;
  }
  lx = x + (side == SIDE_L ? -FLY_Q2 : FLY_Q2);
  ld = d + (vd / 5);
  if (rain) {
    slide = reach - FLY_Q2;
    if (slide > SKID_Q2) slide = SKID_Q2;
    lx += (side == SIDE_L ? -slide : slide);
    *fx = lx;
    *fd = ld;
    *wall = (slide < SKID_Q2) ? 1 : 0;
    *slid = 1;
    *ft = (unsigned char)(FLIGHT_F + (slide * 13) / SKID_Q2);
    return;
  }
  *fx = lx;
  *fd = ld;
  *wall = 0;
  *slid = 0;
  *ft = FLIGHT_F;
}

static unsigned char paper_outcome(unsigned char side, int fx, int fd,
                                   unsigned char wall, unsigned char slid,
                                   signed char *out_row) {
  signed char r = row_at_q2(fd);
  char ch;
  int off, wx;
  *out_row = r;
  if (r < 0) return OUT_STREET;
  ch = route_str[side][r];
  if (ch == '=') return OUT_SPLASH;
  if (side == SIDE_L ? (fx > FENCE_L) : (fx < FENCE_R)) return OUT_STREET;
  if (!is_house_char(ch)) return OUT_GARDEN;
  off = bb_abs(fd - door_d_q2((unsigned char)r));
  if (wall) {
    if (!slid && off <= SLOT_HALF_Q2) return OUT_LETTERBOX;
    return (off <= DOOR_HALF_Q2) ? OUT_DOORSTEP : OUT_GARDEN;
  }
  wx = (side == SIDE_L) ? WALL_L : WALL_R;
  if (bb_abs(fx - wx) <= STEP_Q2 && off <= DOOR_HALF_Q2) return OUT_DOORSTEP;
  if (bb_abs(fx - (side == SIDE_L ? BOX_X_L : BOX_X_R)) <= BOX_HALF_Q2 &&
      bb_abs(fd - door_d_q2((unsigned char)r) - BOX_D_Q2) <= BOX_HALF_Q2) {
    return OUT_SAMPLE;
  }
  return OUT_GARDEN;
}

static void dog_fetches(int px, int pd) {
  unsigned char i;
  for (i = 0; i < haz_n; ++i) {
    Hazard *h = &hazards[i];
    if (h->kind == HZ_DOG && (h->phase == PH_TELL || h->phase == PH_GO) &&
        !(h->flags & HZF_GONE) && bb_abs(h->x - px) < 360 &&
        bb_abs(h->d - pd) < 360) {
      h->phase = PH_AWAY;
      h->t = 0;
      return;
    }
  }
}

static void throw_paper(unsigned char side, unsigned char by) {
  unsigned char i;
  if (throw_cd[side] > 0) return;
  if (in_junction() && bb_abs(heading) > 130) return;
  if (papers == 0) {
    throw_cd[side] = 25;
    return;
  }
  for (i = 0; i < MAX_PAP; ++i) {
    if (!paps[i].active) break;
  }
  if (i == MAX_PAP) return;

  --papers;
  throw_cd[side] = THROW_GAP_F;
  paps[i].active = 1;
  paps[i].landed = 0;
  paps[i].t = 0;
  paps[i].side = side;
  paps[i].by = by;
  paps[i].x = bike_x;
  paps[i].d = bike_d + 40; /* +10 px */
  calc_flight(paps[i].x, paps[i].d, speed, side, wind_now(),
              weather_now() == W_RAIN, &paps[i].fx, &paps[i].fd, &paps[i].wall,
              &paps[i].slid, &paps[i].ft);
  last_flew_q2 = paps[i].fd - bike_d;
  last_flew_valid = 1;

  steer_v += (side == SIDE_L) ? 380 : -380;
  if (steer_v > STEER_V_MAX) steer_v = STEER_V_MAX;
  if (steer_v < -STEER_V_MAX) steer_v = -STEER_V_MAX;
  bb_sfx(SFX_THROW);
  hud();
}

static void land_paper(Paper *p) {
  signed char r;
  unsigned char out =
    paper_outcome(p->side, p->fx, p->fd, p->wall, p->slid, &r);
  unsigned char mult;
  unsigned int pts;
  p->landed = 1;
  if (r >= 0) {
    unsigned char st = house_st[p->side][r];
    if ((out == OUT_LETTERBOX || out == OUT_DOORSTEP) && (st & HF_SUB) &&
        !(st & HF_DONE)) {
      mult = run_multiple();
      if (out == OUT_LETTERBOX) {
        if (run_count < 250) ++run_count;
        pts = worth_pts(PTS_LBOX) * mult;
        house_st[p->side][r] = (unsigned char)((st & ~HF_HEARTS) | HF_DONE | 2);
        ++tally_lbox;
      } else {
        pts = worth_pts(PTS_STEP) * mult;
        house_st[p->side][r] = (unsigned char)(st | HF_DONE);
        ++tally_step;
      }
      add_score(p->by, pts);
      bb_split(1, 1, BB_DARKGREY, BB_YELLOW);
      bb_sfx(SFX_DELIVER);
      hud();
    } else if (out == OUT_SAMPLE && !(st & HF_SUB) && !(st & HF_SAMP)) {
      pts = worth_pts(PTS_SAMPLE);
      add_score(p->by, pts);
      house_st[p->side][r] = (unsigned char)(st | HF_SAMP);
      bb_sfx(SFX_DELIVER);
      hud();
    }
  }
  dog_fetches(p->fx, p->fd);
}

static void update_papers(void) {
  unsigned char i;
  for (i = 0; i < MAX_PAP; ++i) {
    if (!paps[i].active) continue;
    ++paps[i].t;
    if (!paps[i].landed) {
      if (paps[i].t >= paps[i].ft) land_paper(&paps[i]);
    } else if (paps[i].t >= paps[i].ft + 25) {
      paps[i].active = 0;
    }
  }
}

static void judge_houses(void) {
  int behind = bike_d - 800; /* 200 px */
  unsigned char s, r, st, hearts;
  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS; ++r) {
      if (door_d_q2(r) > behind) break;
      st = house_st[s][r];
      if (st & HF_JUDGED) continue;
      st |= HF_JUDGED;
      if ((st & HF_SUB) && !(st & HF_DONE)) {
        ++tally_misses;
        run_count = 0;
        hearts = (unsigned char)(st & HF_HEARTS);
        if (hearts > 0) --hearts;
        st = (unsigned char)((st & ~HF_HEARTS) | hearts | HF_SAD);
        if (hearts == 0) {
          st &= (unsigned char)~HF_SUB;
          ++tally_lost;
        }
      }
      house_st[s][r] = st;
    }
  }
}

/* ---- hazards & traffic ---- */

static void hz_size(const Hazard *h, int *hw, int *hl) {
  switch (h->kind) {
  case HZ_CAR:
    if (h->flags & HZF_BUS) {
      *hw = 52;
      *hl = 160;
    } else if ((h->flags & HZF_ONCOMING) || h->phase >= PH_PAUSE) {
      *hw = 44;
      *hl = 80;
    } else {
      *hw = 76;
      *hl = 40;
    }
    return;
  case HZ_DOG:
    if (h->phase >= PH_GO) {
      *hw = 28;
      *hl = 36;
    } else {
      *hw = 0;
      *hl = 0;
    }
    return;
  case HZ_BLADER:
  case HZ_WALKER:
    *hw = 24;
    *hl = 28;
    return;
  case HZ_CYCLIST:
  case HZ_TOURIST:
    *hw = 24;
    *hl = 52;
    return;
  case HZ_CROSSCAR:
    *hw = 80;
    *hl = 40;
    return;
  case HZ_BUS:
    *hw = 52;
    *hl = 176;
    return;
  case HZ_VAN:
    *hw = 52;
    *hl = 120;
    return;
  case HZ_STALL:
    *hw = 100;
    *hl = 128;
    return;
  default:
    *hw = 0;
    *hl = 0;
    return;
  }
}

static unsigned char hz_solid(const Hazard *h) {
  int hw, hl;
  if (h->flags & HZF_GONE) return 0;
  hz_size(h, &hw, &hl);
  if (hw == 0) return 0;
  if (h->kind == HZ_CAR)
    return ((h->flags & HZF_ONCOMING) || h->phase >= PH_GO) ? 1 : 0;
  if (h->kind == HZ_DOG)
    return (h->phase == PH_GO || h->phase == PH_HOME || h->phase == PH_AWAY)
             ? 1
             : 0;
  return 1;
}

/* velocity in 1/10 px/s */
static void hz_velocity(const Hazard *h, int *vx, int *vd) {
  int sgn = (h->side == SIDE_L) ? -1 : 1;
  *vx = 0;
  *vd = 0;
  if ((h->flags & HZF_HELD) && h->kind != HZ_DOG) return;
  if (h->kind == HZ_CAR) {
    if (h->flags & HZF_ONCOMING) {
      if (h->phase >= PH_GO) *vd = -1100;
    } else if (h->phase == PH_GO) {
      *vx = -sgn * 650;
    } else if (h->phase == PH_AWAY) {
      *vd = (h->side == SIDE_R) ? 1600 : -1200;
    }
  } else if (h->kind == HZ_DOG && h->phase == PH_GO) {
    int tx = (h->side == SIDE_L) ? (bike_x < 856 ? bike_x : 856)
                                 : (bike_x > 1064 ? bike_x : 1064);
    int dx = tx - h->x;
    int dd = bike_d - h->d;
    *vx = (dx > 0) ? 1200 : (dx < 0 ? -1200 : 0);
    *vd = (dd > 0) ? 1350 : (dd < 0 ? -1350 : 0);
  } else if (h->kind == HZ_BLADER && h->phase == PH_GO) {
    *vd = -700;
  } else if (h->kind == HZ_CYCLIST && h->phase == PH_GO) {
    *vd = (h->side == SIDE_R) ? 580 : -850;
  } else if (h->kind == HZ_CROSSCAR) {
    *vx = (h->side == SIDE_L) ? 1700 : -1700;
  } else if (h->kind == HZ_TOURIST && h->phase == PH_GO) {
    *vd = (h->side == SIDE_R) ? 800 : -950;
  } else if (h->kind == HZ_BUS && h->phase == PH_AWAY) {
    *vd = (h->side == SIDE_R) ? 1200 : -1000;
  } else if (h->kind == HZ_CART && h->phase == PH_GO) {
    *vd = -240;
  } else if (h->kind == HZ_VAN && h->phase == PH_GO) {
    *vd = 620;
  } else if (h->kind == HZ_WALKER && h->phase == PH_GO) {
    *vx = -sgn * 340;
  }
}

static unsigned int cycle_gap_frames(unsigned char side) {
  unsigned char busy = 100;
  unsigned int base_cs; /* hundredths of a second */
  unsigned int pct;     /* 60..140 */
  unsigned char w = weather_now();
  if (w == W_RAIN)
    busy = 55;
  else if (w == W_MARKET)
    busy = 60;
  else if (w == W_BUNDLES)
    busy = 80;
  base_cs =
    (unsigned int)(((unsigned long)(side == SIDE_L ? 180 : 280) * 100UL) /
                   busy);
  pct = (unsigned int)(60 + (((unsigned int)bb_rnd() * 81U) >> 8));
  /* convert cs * pct / 100 to frames (* 50 / 100 = / 2) */
  return (unsigned int)(((unsigned long)base_cs * pct) / 200UL);
}

static void cycle_traffic(void) {
  unsigned char s;
  for (s = 0; s < 2; ++s) {
    int d;
    signed char r;
    if (ride_t < cycle_next[s]) continue;
    cycle_next[s] = ride_t + cycle_gap_frames(s);
    if (haz_n >= MAX_HAZARDS) continue;
    d = bike_d + (s == SIDE_L ? 2240 : 1880);
    r = row_at_q2(d);
    if (r < 0) continue;
    if (!turned && d > JD_Q2 - MOUTH_HALF_Q2) continue;
    if (route_str[0][r] == '=') continue;
    init_hazard(&hazards[haz_n], HZ_CYCLIST, s, (unsigned char)r, 0);
    hazards[haz_n].d = d;
    hazards[haz_n].phase = PH_GO;
    hazards[haz_n].seg = turned;
    ++haz_n;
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

static void update_hazards(void) {
  unsigned char i;
  for (i = 0; i < haz_n; ++i) {
    Hazard *h = &hazards[i];
    int ahead, vx, vd, hw, hl, nx, nd;
    unsigned char touch = 0; /* 1=harmless, 2=crash */
    if ((h->flags & HZF_GONE) || h->seg > turned) continue;
    ++h->t;
    ahead = h->d - bike_d;

    /* wake */
    if (h->kind == HZ_CAR) {
      if (h->flags & HZF_ONCOMING) {
        if (h->phase == PH_WAIT && ahead < 2480) h->phase = PH_GO;
      } else {
        if (h->phase == PH_WAIT && ahead < 1320) {
          h->phase = PH_TELL;
          h->t = 0;
        } else if (h->phase == PH_TELL && h->t > CAR_TELL_F) {
          h->phase = PH_GO;
          h->t = 0;
        } else if (h->phase == PH_GO &&
                   bb_abs(h->x -
                          (h->side == SIDE_L ? CAR_LANE_L : CAR_LANE_R)) < 12) {
          h->phase = PH_PAUSE;
          h->t = 0;
        } else if (h->phase == PH_PAUSE && h->t > 25) {
          h->phase = PH_AWAY;
          h->t = 0;
        }
      }
    } else if (h->kind == HZ_DOG) {
      if (h->phase == PH_WAIT && ahead < 1080) {
        h->phase = PH_TELL;
        h->t = 0;
      } else if (h->phase == PH_TELL && h->t > DOG_TELL_F) {
        h->phase = PH_GO;
        h->t = 0;
      } else if (h->phase == PH_GO && h->t > DOG_CHASE_F) {
        h->phase = PH_HOME;
        h->t = 0;
      }
    } else if (h->kind == HZ_SPRINKLER) {
      if (ahead < 2080 && ahead > -800) {
        unsigned int cyc = h->t % SPRAY_CYC_F;
        unsigned char ph =
          (cyc < SPRAY_OFF_F)
            ? PH_WAIT
            : (cyc < SPRAY_OFF_F + SPRAY_HISS_F ? PH_TELL : PH_GO);
        if (ph != PH_GO) h->flags &= (unsigned char)~HZF_TOUCHED;
        h->phase = ph;
      } else {
        h->t = 0;
      }
    } else if (h->kind == HZ_BUS) {
      if (h->phase == PH_WAIT && ahead < 1680) {
        h->phase = PH_TELL;
        h->t = 0;
      } else if (h->phase == PH_TELL && h->t > BUS_DWELL_F) {
        h->phase = PH_AWAY;
        h->t = 0;
      }
    } else if (h->kind == HZ_VAN) {
      if (h->side == SIDE_R && h->phase == PH_WAIT && ahead < 1680) {
        h->phase = PH_GO;
        h->t = 0;
      }
    } else if (h->kind == HZ_PIGEONS) {
      if (h->phase == PH_WAIT && ahead < 520 && bb_abs(h->x - bike_x) < 360) {
        h->phase = PH_GO;
        h->t = 0;
      }
    } else if (h->kind == HZ_BLADER || h->kind == HZ_CART ||
               h->kind == HZ_WALKER || h->kind == HZ_CYCLIST ||
               h->kind == HZ_TOURIST) {
      if (h->phase == PH_WAIT && ahead < 2000) {
        h->phase = PH_GO;
        h->t = 0;
      }
    }

    /* move */
    hz_velocity(h, &vx, &vd);
    h->x += vx / 125;
    h->d += vd / 125;
    if (h->kind == HZ_CAR && h->phase == PH_GO && !(h->flags & HZF_ONCOMING)) {
      int lane = (h->side == SIDE_L) ? CAR_LANE_L : CAR_LANE_R;
      if (h->side == SIDE_L && h->x > lane) h->x = lane;
      if (h->side == SIDE_R && h->x < lane) h->x = lane;
    }
    if (h->d < bike_d - 2400) {
      h->flags |= HZF_GONE;
      continue;
    }

    /* collision with bike */
    if (state != ST_PLAY || h->seg != turned) continue;
    nx = bb_abs(h->x - bike_x);
    nd = bb_abs(h->d - bike_d);
    if (h->kind == HZ_PUDDLE) {
      if (!(h->flags & HZF_TOUCHED) && nx < 80 + BIKE_HW && nd < 56 + BIKE_HL)
        touch = 1;
    } else if (h->kind == HZ_SPRINKLER) {
      if (h->phase == PH_GO && !(h->flags & HZF_TOUCHED) &&
          nd < 184 + BIKE_HL) {
        if (h->side == SIDE_L ? (bike_x - BIKE_HW < CURB_L + 184)
                              : (bike_x + BIKE_HW > CURB_R - 184))
          touch = 1;
      }
    } else if (h->kind == HZ_CART) {
      if (nx < 56 + BIKE_HW && nd < 56 + BIKE_HL) touch = 1;
    } else if (h->kind == HZ_BUS && h->phase == PH_TELL) {
      int bl = (h->side == SIDE_L) ? BIKE_LANE_L : BIKE_LANE_R;
      if (bb_abs(bike_x - bl) < 52 + BIKE_HW && nd < 48 + BIKE_HL &&
          safe_t == 0)
        touch = 2;
      else if (hz_solid(h)) {
        hz_size(h, &hw, &hl);
        if (nx < hw + BIKE_HW - 4 && nd < hl + BIKE_HL - 6) touch = 2;
      }
    } else if (hz_solid(h)) {
      hz_size(h, &hw, &hl);
      if (nx < hw + BIKE_HW - 4 && nd < hl + BIKE_HL - 6) touch = 2;
    }

    if (touch == 1) {
      h->flags |= HZF_TOUCHED;
      if (h->kind == HZ_PUDDLE) {
        splash_t = SPLASH_F;
      } else if (h->kind == HZ_SPRINKLER) {
        if (papers > 0) --papers;
        hud();
      } else if (h->kind == HZ_CART) {
        h->flags |= HZF_GONE;
        papers += 10;
        if (papers > MAX_PAPERS) papers = MAX_PAPERS;
        bb_sfx(SFX_DELIVER);
        hud();
      }
    } else if (touch == 2) {
      if (safe_t > 0) continue;
      if (hz_is_rider(h->kind) && bb_abs(speed - vd) < 700) {
        int away = (bike_x < h->x) ? -1 : 1;
        steer_v = away * 1400;
        bike_x += away * 12;
        speed = vd > 0 ? vd : 0;
        safe_t = 18;
        continue;
      }
      crash_bike();
      return;
    }
  }
}

/* ---- riding, junction & canal ---- */

static unsigned char open_at_junction(int x, int d) {
  unsigned char road = (x > CURB_L + BIKE_R_Q2 && x < CURB_R - BIKE_R_Q2 &&
                        d < WORKS_D_Q2 - BIKE_R_Q2);
  unsigned char mouth =
    (d > JD_Q2 - MOUTH_HALF_Q2 + BIKE_R_Q2 &&
     d < JD_Q2 + MOUTH_HALF_Q2 - BIKE_R_Q2 && x < CURB_R - BIKE_R_Q2);
  return road || mouth;
}

static void onto_new_street(void) {
  int ox = bike_x, od = bike_d;
  int s = bb_sin((unsigned char)(heading >> 4));
  int c = bb_cos((unsigned char)(heading >> 4));
  turned = 1;
  stuck_t = 0;
  bike_x = MID_X + (od - JD_Q2);
  bike_d = JD_Q2 + (MID_X - ox);
  speed = (int)(((long)speed * s) / 127);
  if (speed < SPEED_MIN / 2) speed = SPEED_MIN / 2;
  steer_v = (int)(((long)speed * c) / 127);
  heading = 0;
}

static void ride_junction(signed char steer, signed char pedal) {
  unsigned char blocked = (speed < 50);
  int want, step, nx, nd, ds;
  unsigned char a;
  signed char eff_steer = steer;

  if (steer != 0 || pedal < 0)
    stuck_t = 0;
  else if (blocked)
    ++stuck_t;

  if (stuck_t > ASSIST_F) {
    unsigned char past = (bike_d > JD_Q2 + MOUTH_HALF_Q2 - BIKE_R_Q2 - 32);
    int target;
    if (past) {
      bike_d -= 3; /* ~40 px/s */
      speed = 0;
    }
    target = (past || bike_d <= JD_Q2 - 120) ? 0 : 1024;
    if (heading < target - 20)
      eff_steer = -1;
    else if (heading > target + 20)
      eff_steer = 1;
    else
      eff_steer = 0;
  }

  ds = (stuck_t > ASSIST_F) ? 15 : 25; /* TURN_RATE ~ 1.9 rad/s */
  heading -= eff_steer * ds;
  if (heading < -224) heading = -224;
  if (heading > 1168) heading = 1168;

  want = (pedal > 0) ? CRUISE : (pedal < 0 ? 0 : (CRUISE * 3) / 4);
  if (want > speed) {
    speed += 18;
    if (speed > want) speed = want;
  } else if (want < speed) {
    speed -= 48;
    if (speed < want) speed = want;
  }

  a = (unsigned char)(heading >= 0 ? (heading >> 4) : (256 + (heading >> 4)));
  bike_d_rem += speed;
  step = bike_d_rem / 125;
  bike_d_rem -= step * 125;
  nx = bike_x - (int)(((long)bb_sin(a) * step) / 127);
  nd = bike_d + (int)(((long)bb_cos(a) * step) / 127);
  if (step == 0 && speed > 0) {
    int tx = bike_x - (bb_sin(a) > 32 ? 1 : (bb_sin(a) < -32 ? -1 : 0));
    int td = bike_d + (bb_cos(a) > 32 ? 1 : (bb_cos(a) < -32 ? -1 : 0));
    if (!open_at_junction(tx, td)) {
      speed = 0;
      bike_d_rem = 0;
    }
  } else if (open_at_junction(nx, nd)) {
    bike_x = nx;
    bike_d = nd;
  } else {
    speed = 0;
    bike_d_rem = 0;
  }
  if (bike_x < CURB_L - 80) onto_new_street();
}

static void ride_bike(signed char steer, signed char pedal) {
  int lim_l, lim_r, want, top, rate, adv, q, before;
  unsigned char stop_red = 0;

  if (in_junction()) {
    ride_junction(steer, pedal);
    return;
  }
  heading = 0;

  if (steer != 0) {
    int acc = 30; /* tuned for loaded cargo bike */
    if ((steer < 0 && steer_v > 0) || (steer > 0 && steer_v < 0)) acc = 44;
    steer_v += steer * acc;
    if (steer_v > STEER_V_MAX) steer_v = STEER_V_MAX;
    if (steer_v < -STEER_V_MAX) steer_v = -STEER_V_MAX;
  } else {
    /* heavy front box slowly self-centers */
    steer_v = (int)(((long)steer_v * 98) / 100);
    if (bb_abs(steer_v) < 15) steer_v = 0;
  }

  bike_x_rem += steer_v;
  q = bike_x_rem / 125;
  bike_x += q;
  bike_x_rem -= q * 125;

  lim_l = (state == ST_CANAL) ? QUAY_L : RIDE_L;
  lim_r = (state == ST_CANAL) ? QUAY_R : RIDE_R;
  if (bike_x < lim_l) {
    bike_x = lim_l;
    if (bb_abs(steer_v) > 300) {
      speed = (int)(((long)speed * 85) / 100);
      if (speed < SPEED_MIN) speed = SPEED_MIN;
    }
    steer_v = -(int)(((long)steer_v * 45) / 100);
  } else if (bike_x > lim_r) {
    bike_x = lim_r;
    if (bb_abs(steer_v) > 300) {
      speed = (int)(((long)speed * 85) / 100);
      if (speed < SPEED_MIN) speed = SPEED_MIN;
    }
    steer_v = -(int)(((long)steer_v * 45) / 100);
  }

  if (pedal < 0 && state == ST_PLAY && !turned && STOP_D_Q2 >= bike_d - 2 &&
      (STOP_D_Q2 - bike_d) < 640 && !light_is_green()) {
    stop_red = 1;
  }

  top = top_speed_now();
  if (stop_red) {
    want = 0;
  } else if (pedal > 0) {
    want = top;
  } else if (pedal < 0) {
    want = SPEED_MIN;
  } else {
    unsigned char p = pace_10();
    if (p > 12) p = 12;
    want = (int)(((long)CRUISE * p) / 10);
  }
  if (want > top) want = top;

  rate = stop_red ? 46 : (want < speed ? 22 : 12);
  if (want > speed) {
    speed += rate;
    if (speed > want) speed = want;
  } else if (want < speed) {
    speed -= rate;
    if (speed < want) speed = want;
  }

  adv = splash_t ? (int)(((long)speed * 6) / 10) : speed;
  before = bike_d;
  bike_d_rem += adv;
  q = bike_d_rem / 125;
  bike_d += q;
  bike_d_rem -= q * 125;

  if (stop_red && before <= STOP_D_Q2 && bike_d > STOP_D_Q2) {
    bike_d = STOP_D_Q2;
    speed = 0;
  }
}

/* ---- canal run ---- */

static unsigned int target_points(int x_q2) {
  int dist = bb_abs(x_q2 - QUAY_MID) - 380; /* 95 * 4 */
  long pts;
  if (dist < 0) dist = 0;
  if (dist > 380) dist = 380;
  pts = 50L + ((long)dist * 450L) / 380L;
  return (unsigned int)(((pts + 25L) / 50L) * 50L);
}

static void start_canal(void) {
  unsigned char i;
  int d = 1200;
  state = ST_CANAL;
  state_t = CANAL_F;
  bike_x = QUAY_MID;
  bike_d = 0;
  bike_x_rem = bike_d_rem = 0;
  speed = CRUISE;
  steer_v = 0;
  for (i = 0; i < MAX_PAP; ++i) paps[i].active = 0;
  targ_n = 0;
  for (i = 0; i < MAX_TARGETS; ++i) {
    targets[i].x = (i & 1) ? (320 * 4) : (60 * 4);
    targets[i].d = d;
    targets[i].vd = 0;
    targets[i].hit = 0;
    d += 480;
    ++targ_n;
  }
  bb_text(13, 12, "NYHAVN QUAY!  ", BB_YELLOW);
}

static void canal_throw(unsigned char side, unsigned char by) {
  unsigned char i;
  if (throw_cd[side] > 0) return;
  for (i = 0; i < MAX_PAP; ++i) {
    if (!paps[i].active) break;
  }
  if (i == MAX_PAP) return;
  throw_cd[side] = THROW_GAP_F;
  paps[i].active = 1;
  paps[i].landed = 0;
  paps[i].t = 0;
  paps[i].ft = FLIGHT_F;
  paps[i].side = side;
  paps[i].by = by;
  paps[i].x = bike_x;
  paps[i].d = bike_d + 40;
  paps[i].fx = bike_x + (side == SIDE_L ? -FLY_Q2 : FLY_Q2);
  paps[i].fd = paps[i].d + (speed / 10);
  bb_sfx(SFX_THROW);
}

static void next_day(void) {
  if (day == 6) {
    unsigned char kept = subscribers_count();
    score += (unsigned long)kept * PTS_KEPT;
    ++lives;
    state = ST_WEEK;
    state_t = TALLY_F;
    bb_sfx(SFX_DELIVER);
    hud();
    return;
  }
  ++day;
  begin_day();
}

static void update_canal(void) {
  unsigned char i, k;
  if (throw_cd[0]) --throw_cd[0];
  if (throw_cd[1]) --throw_cd[1];
  for (i = 0; i < targ_n; ++i) targets[i].d += targets[i].vd;

  for (i = 0; i < MAX_PAP; ++i) {
    if (!paps[i].active) continue;
    ++paps[i].t;
    if (!paps[i].landed && paps[i].t >= FLIGHT_F) {
      paps[i].landed = 1;
      for (k = 0; k < targ_n; ++k) {
        if (!targets[k].hit && bb_abs(targets[k].x - paps[i].fx) < 60 &&
            bb_abs(targets[k].d - paps[i].fd) < 60) {
          targets[k].hit = 1;
          add_score(paps[i].by, target_points(targets[k].x));
          bb_sfx(SFX_DELIVER);
          hud();
          break;
        }
      }
    } else if (paps[i].landed && paps[i].t >= FLIGHT_F + 20) {
      paps[i].active = 0;
    }
  }
  if (--state_t == 0) next_day();
}

/* ---- day/game transitions ---- */

static void end_game(void) {
  if (score > best) best = score;
  state = ST_OVER;
  state_t = 0;
  cont_t = subscribers_count() > 0 ? CONT_F : 0;
  bb_music(BB_STOP);
  bb_text(15, 11, "GAME  OVER", BB_RED);
  if (cont_t)
    bb_text(11, 14, "FIRE TO CONTINUE", BB_WHITE);
  else
    bb_text(14, 14, "PRESS  FIRE", BB_WHITE);
}

static void continue_day(void) {
  lives = START_LIVES;
  score = 0;
  score2 = 0;
  run_count = 0;
  begin_day();
}

static void end_day(void) {
  unsigned char s, r, delivered;
  bike_d += 1600;
  judge_houses();
  bike_d -= 1600;

  delivered = (unsigned char)(tally_lbox + tally_step);
  if (tally_misses == 0 && delivered > 0) {
    score += (unsigned long)PTS_PERFECT * (day + 1);
  }

  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS; ++r) {
      if ((house_st[s][r] & HF_SAMP) && !(house_st[s][r] & HF_SUB)) {
        if (bb_rnd() < 154) { /* ~60% */
          house_st[s][r] =
            (unsigned char)((house_st[s][r] & ~HF_HEARTS) | HF_SUB | 2);
          ++tally_won;
        }
      }
    }
  }

  if (subscribers_count() == 0) {
    end_game();
    return;
  }
  state = ST_TALLY;
  state_t = TALLY_F;
  bb_sfx(SFX_DELIVER);
  bb_text(12, 12, "DAY  COMPLETE!", BB_YELLOW);
  hud();
}

static void update_play(void) {
  ++ride_t;
  cycle_traffic();
  if (throw_cd[0]) --throw_cd[0];
  if (throw_cd[1]) --throw_cd[1];
  if (safe_t) --safe_t;
  if (splash_t) --splash_t;

  update_papers();
  update_hazards();
  judge_houses();

  if (state != ST_PLAY) return;

  if (on_bridge() && (bike_x - BIKE_HW < RAIL_L || bike_x + BIKE_HW > RAIL_R)) {
    crash_bike();
    return;
  }
  if (bb_abs(bike_x - MID_X) < STATUE_HALF_Q2 + BIKE_HW - 4 &&
      bb_abs(bike_d - STATUE_D_Q2) < STATUE_HALF_Q2 + BIKE_HL - 6) {
    crash_bike();
    return;
  }
  if (subscribers_count() == 0) {
    end_game();
    return;
  }
  if (bike_d >= END_D_Q2) {
    end_day();
  }
}

static void update_crash(void) {
  unsigned char i;
  ++ride_t;
  update_hazards();
  update_papers();
  if (--state_t > 0) return;

  if (lives > 0) --lives;
  hud();
  if (lives == 0) {
    end_game();
    return;
  }
  for (i = 0; i < haz_n; ++i) {
    if (hz_solid(&hazards[i]) && hazards[i].d > bike_d - 640 &&
        hazards[i].d < bike_d + 1040) {
      hazards[i].flags |= HZF_GONE;
    }
  }
  bike_x = (bb_abs(bike_d - STATUE_D_Q2) < 600) ? (MID_X + 144) : MID_X;
  steer_v = 0;
  heading = 0;
  stuck_t = 0;
  speed = (CRUISE * 8) / 10;
  safe_t = SAFE_F;
  state = ST_PLAY;
}

/* ---- C64 rendering ---- */

static void draw_sprites(void) {
  unsigned char i, slot;
  int sx, sy;

  /* bike sprite (hi-res outline + multicolour body) */
  sx = (bike_x >> 2) - 86;
  if (sx < 24) sx = 24;
  if (sx > 280) sx = 280;
  if (!safe_t || (bb_frames & 2)) {
    bb_spr(SLOT_BIKE_HI, SPR_BIKE_HI, sx, 154);
    bb_spr(SLOT_BIKE, SPR_BIKE, sx, 154);
  } else {
    bb_spr_hide(SLOT_BIKE_HI);
    bb_spr_hide(SLOT_BIKE);
  }

  /* papers (slots 1..2) */
  slot = 0;
  for (i = 0; i < MAX_PAP && slot < 2; ++i) {
    int px, pd;
    if (!paps[i].active) continue;
    if (paps[i].landed) {
      px = paps[i].fx;
      pd = paps[i].fd;
    } else {
      px = paps[i].x +
           (int)(((long)(paps[i].fx - paps[i].x) * paps[i].t) / paps[i].ft);
      pd = paps[i].d +
           (int)(((long)(paps[i].fd - paps[i].d) * paps[i].t) / paps[i].ft);
    }
    sx = (px >> 2) - 86;
    sy = 154 - ((pd - bike_d) >> 3);
    if (sx >= 8 && sx <= 304 && sy >= 12 && sy <= 192) {
      bb_spr((unsigned char)(SLOT_PAP0 + slot), SPR_PAPER, sx, sy);
      ++slot;
    }
  }
  while (slot < 2) {
    bb_spr_hide((unsigned char)(SLOT_PAP0 + slot));
    ++slot;
  }

  /* visible hazards (slots 3, 4, 5, 7) */
  slot = 0;
  for (i = 0; i < haz_n && slot < 4; ++i) {
    unsigned char sp;
    if ((hazards[i].flags & HZF_GONE) || hazards[i].seg != turned) continue;
    sy = 154 - ((hazards[i].d - bike_d) >> 3);
    if (sy < 12 || sy > 192) continue;
    sx = (hazards[i].x >> 2) - 86;
    if (sx < 8 || sx > 304) continue;
    sp = (slot == 3) ? SLOT_HZ3 : (unsigned char)(SLOT_HZ0 + slot);
    bb_spr(sp,
           (hazards[i].kind == HZ_CART || hazards[i].kind == HZ_PUDDLE)
             ? SPR_BUNDLE
             : SPR_CAR,
           sx, sy);
    ++slot;
  }
  while (slot < 4) {
    bb_spr_hide(slot == 3 ? SLOT_HZ3 : (unsigned char)(SLOT_HZ0 + slot));
    ++slot;
  }
}

static void show_title(void) {
  state = ST_TITLE;
  bb_splits_clear();
  bb_colors(BB_BLUE, BB_DARKGREY, BB_GREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_music(SONG_DAWN);
  if (best) {
    unsigned int b = best > 65535UL ? 65535U : (unsigned int)best;
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_num(19, 20, b, 5, BB_WHITE);
  }
}

int main(void) {
  signed char steer, pedal;
  bb_init();
  show_title();

  for (;;) {
    bb_frame();

    if (state == ST_TITLE) {
      if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
        two_player ^= 1;
        bb_sfx(SFX_THROW);
      }
      bb_text(12, 12, two_player ? "  1P SOLO   " : "> 1P SOLO   ",
              two_player ? BB_GREY : BB_LIGHTGREEN);
      bb_text(12, 14, two_player ? "> 2P TANDEM " : "  2P TANDEM ",
              two_player ? BB_LIGHTGREEN : BB_GREY);
      bb_text(14, 22, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
              BB_WHITE);
      bb_spr(SLOT_BIKE, SPR_BIKE, 152, 72);
      if (bb_btnp(BB_FIRE)) start_game(two_player);
      continue;
    }

    if (state == ST_CARD) {
      if (--state_t == 0 || (state_t < CARD_F - 40 && bb_btnp(BB_FIRE))) {
        state = ST_PLAY;
        setup_street_gfx();
        bb_music((unsigned char)(day % 3));
      }
      continue;
    }

    if (state == ST_PLAY || state == ST_CANAL) {
      if ((bb_frames & 1) == 0) bb_char_scroll_down(TILE_DASH);
      if ((bb_frames & 7) == 0)
        bb_split_mc(1, 1, BB_DARKGREY, BB_BLACK, BB_GREY, BB_LIGHTGREY);

      if (!two_player && bb_btnp2(BB_FIRE)) join_tandem();

      steer = 0;
      if (two_player ? bb_btn1(BB_LEFT) : bb_btn(BB_LEFT))
        steer = -1;
      else if (two_player ? bb_btn1(BB_RIGHT) : bb_btn(BB_RIGHT))
        steer = 1;

      pedal = 0;
      if (two_player ? bb_btn2(BB_UP) : bb_btn(BB_UP))
        pedal = 1;
      else if (two_player ? bb_btn2(BB_DOWN) : bb_btn(BB_DOWN))
        pedal = -1;

      ride_bike(steer, pedal);

      /* scroll street tiles (rows 1..23, preserving row 24 bottom HUD bar) */
      while (bike_d - scroll_d >= 56) {
        scroll_d += 56;
        bb_scroll_down(1, 23);
        draw_top_street(bike_d + 1120);
        if ((row_cnt & 3) == 0) hud();
      }

      /* throwing */
      if (state == ST_PLAY) {
        if (two_player) {
          if (bb_btnp1(BB_FIRE)) throw_paper(SIDE_L, 0);
          if (bb_btnp2(BB_FIRE)) throw_paper(SIDE_R, 1);
        } else if (bb_btnp(BB_FIRE)) {
          if (bb_btn(BB_LEFT))
            throw_paper(SIDE_L, 0);
          else if (bb_btn(BB_RIGHT))
            throw_paper(SIDE_R, 0);
          else
            throw_paper(bike_x < MID_X ? SIDE_L : SIDE_R, 0);
        }
        update_play();
      } else {
        if (two_player) {
          if (bb_btnp1(BB_FIRE)) canal_throw(SIDE_L, 0);
          if (bb_btnp2(BB_FIRE)) canal_throw(SIDE_R, 1);
        } else if (bb_btnp(BB_FIRE)) {
          canal_throw(bb_btn(BB_LEFT) ? SIDE_L : SIDE_R, 0);
        }
        update_canal();
      }
      draw_sprites();
      continue;
    }

    if (state == ST_CRASH) {
      update_crash();
      draw_sprites();
      continue;
    }

    if (state == ST_TALLY) {
      if (--state_t == 0) start_canal();
      continue;
    }

    if (state == ST_WEEK) {
      if (--state_t == 0) {
        ++week;
        day = 0;
        begin_day();
      }
      continue;
    }

    if (state == ST_OVER) {
      ++state_t;
      if (cont_t > 0) {
        --cont_t;
        if (bb_btnp(BB_FIRE)) {
          continue_day();
          continue;
        }
      } else if (state_t >= 25 && bb_btnp(BB_FIRE)) {
        show_title();
      }
    }
  }
}
