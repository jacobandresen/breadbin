/* Raider - carrier-launched vertical fighter sweep (1P or 2P wingman).
 * Made with the Breadbin Studio.
 *
 *   left/right  steer (double-tap to break)    up/down  throttle (don't stall!)
 *   fire        guns                           2P port 1: wingman (join any time!)
 *
 * Take off from the carrier, shoot down formations until the lone ace arrives,
 * then bring down the giant bomber at the end of each of the seven levels. */

#include "bb.h"
#include "assets.h"
#include "bbgame.h"

#include <string.h>

/* Sprites: player 1, player 2 and the shots have their own, unless there is no player 2; the giant takes the last two,
 * and what flies takes the others. Those left over show more of the shots. */
#define SLOT_P1    0
#define SLOT_P2    1
#define SLOT_SHOT  2
#define SLOT_FOE   3
#define SLOT_GIANT 6

/* The sky is 0..4000 both ways; all else is per frame, 50 a second. */
#define SKY       4000
#define BREAK_DUR 15
#define BREAK_CD  200

/* Within r of each other. */
#define NEAR(a, b, r) ((unsigned int)((a) - (b) + (r)) < 2 * (r))
/* Half the width a round can hit: a plane's guns are 127 to each side, and at 120 both missed a player dead ahead. */
#define HIT_HALF 130

enum { ST_TITLE, ST_TAKEOFF, ST_PLAY, ST_CONTINUE, ST_WON };
enum { PK_NONE, PK_FIGHTER, PK_RAIDER, PK_ACE };
enum { DR_NONE, DR_CRATE, DR_GUN, DR_REPAIR, DR_BOAT, DR_RAFT, DR_MEDAL };
enum { TK_GUN = 1, TK_LASER };

/* What a plane is up to (epflags). */
#define F_BURNS  1
#define F_BEHIND 2 /* came from behind */
#define F_DUEL   4 /* the lone ace */

/* The ways a giant fires. */
#define BM_FAN      1
#define BM_AIM      2
#define BM_SWEEP    4
#define BM_CURTAIN  8

#define MAX_PSHOTS  24
#define MAX_ESHOTS  20
#define MAX_PLANES  10
#define MAX_DROPS   8
#define MAX_ISLANDS 8 /* (at sea there are never more than 3) */
#define MAX_FLAK    8
#define MAX_TURRETS 12

#define BURN_DUR    50 /* 1.0 sec fall; first 60% (< 30) chains */
#define BURN_CHAIN  30

/* Per-gun-step tables (guns 1..5) */
static const unsigned char GUN_ROUNDS[5] = {2, 3, 5, 6, 8};
static const unsigned char GUN_CD[5] = {9, 9, 8, 7, 6};

/* The islands: a small, a middle and a large one; and a flak gun on the last level's land, which is one too */
#define ON_LAND 3
static const unsigned char ISL_GUNS[4] = {1, 2, 3, 1};
static const unsigned char ISL_HP[4] = {26, 46, 74, 4};
static const unsigned int ISL_PTS[4] = {150, 260, 420, 560};

/* The levels are the rooms from "level 1" on, each with its giant: the guns and
 * lasers it has are painted on it. Its values are the giant's name, the planes to
 * shoot down before it comes, the hits it takes, the rounds in a burst, and the
 * ways it fires in. A level more is a room more. */
#define LEVELS       (ROOM_COUNT - ROOM_LEVEL_1)
#define LEVEL_ROOM   (ROOM_LEVEL_1 - 1 + level)
#define LEVEL_QUOTA  room_kills[LEVEL_ROOM]
#define GIANT_LEFT   10 /* where the giant is in the room */
#define GIANT_TOP    5
#define GIANT_WIDTH  21
#define GIANT_HEIGHT 10

/* ---- game state ---- */
static unsigned char state;
static unsigned char level;
static unsigned char lives, health, guns;
static unsigned int ammo;
static unsigned long score, best, best_was;
static unsigned int streak;
static unsigned int level_kills;
static unsigned char won;
static const char *called;   /* what the bar calls out */
static unsigned char call_t; /* and how long yet */

/* Player 1 & Wingman (index 0 = P1, index 1 = P2) */
static int px[2], py[2];
static unsigned char two_player;
static unsigned char w_lives, w_health, w_guns;
static unsigned int w_respawn_t, w_hurt_t;
static unsigned int w_form_t, w_pay_t;
static unsigned char
  w_slip_t; /* out of its place for so long: 0.6 s are let go */
static unsigned char invuln_cheat; /* for testing / god mode */

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned char steer_speed = 40;
unsigned char break_speed = 40; /* breaking away: tap twice */

/* Flight physics */
static int airspeed;            /* 1000 = 1.0 cruise */
static unsigned int stall_hold; /* frames holding back */
static unsigned char stalling;
static unsigned int stall_t;
static unsigned int cough_dur; /* remaining frames of active cough */
static unsigned int hurt_t, respawn_t;
static unsigned int takeoff_t; /* 0..1100; +2 normal, +5 holding fire */
static unsigned int cont_t;    /* 9s continue timer */
static unsigned char scroll_t;
static const char *said; /* what the top bar's free place shows */

/* Break maneuver */
static unsigned char break_t[2];
static signed char break_dir[2];
static unsigned int break_cd[2];
static unsigned char tap_dir[2];
static unsigned char tap_t[2];

/* Which of the rounds, the enemy's rounds and the flak shells are in the air */
static unsigned char live[MAX_PSHOTS + MAX_ESHOTS + MAX_FLAK];
#define pson   live
#define eson   (live + MAX_PSHOTS)
#define flakon (live + MAX_PSHOTS + MAX_ESHOTS)

/* Player fire */
static unsigned char fire_cd;
static short psx[MAX_PSHOTS], psy[MAX_PSHOTS];
static signed char psvx[MAX_PSHOTS];

/* Enemy shots */
static short esx[MAX_ESHOTS], esy[MAX_ESHOTS];
static signed char esvx[MAX_ESHOTS], esvy[MAX_ESHOTS];

/* Enemy planes */
static unsigned char pkind[MAX_PLANES]; /* 0=off, 1=fighter, 2=raider, 3=ace */
static unsigned char plane_cap, drop_cap; /* none from here on */
static short epx[MAX_PLANES], epy[MAX_PLANES];
static signed char epvx[MAX_PLANES], epvy[MAX_PLANES];
/* where to: 65536 is all the way round, 0 is down and 16384 is right */
static unsigned short ephead[MAX_PLANES];
static unsigned char epleg[MAX_PLANES], epleg_t[MAX_PLANES]; /* its plan */
static unsigned char epmir[MAX_PLANES];  /* it turns the other way */
static signed char epturn[MAX_PLANES];   /* how much it turns in this leg */
static unsigned char epage[MAX_PLANES];  /* in steps of two frames, up to 255 */
static signed char eproll[MAX_PLANES];   /* an ace on its way aside */
static unsigned char eprest[MAX_PLANES]; /* until it can do so again */
#define ACE_REST  38                     /* 1.5 s, every second frame */
#define NO_TARGET 99
static unsigned char epband[MAX_PLANES]; /* its y / 256 + 1, for the rounds */
static unsigned char ephp[MAX_PLANES];
static unsigned char epform[MAX_PLANES];  /* formation slot id (1..4), 0=none */
static unsigned char epflags[MAX_PLANES]; /* F_... */
static unsigned char epburn[MAX_PLANES]; /* burn frames elapsed (0..BURN_DUR) */
static unsigned char epchain[MAX_PLANES];  /* chain count */
static unsigned char epburst[MAX_PLANES];  /* rounds left in current burst */
static unsigned char epfire_t[MAX_PLANES]; /* frames until next shot */
#define FORMS 6
static unsigned char form_orig[FORMS + 1];
static unsigned char form_alive[FORMS + 1];
static unsigned char next_form_id;

/* Pickups & sea targets */
static unsigned char drkind[MAX_DROPS];
static int drx[MAX_DROPS], dry[MAX_DROPS];

/* Islands */
static unsigned char islon[MAX_ISLANDS], isl_cap; /* none from isl_cap on */
static unsigned char islsize[MAX_ISLANDS];
static int islx[MAX_ISLANDS], isly[MAX_ISLANDS];
static unsigned char islhp[MAX_ISLANDS];
static unsigned int islfire[MAX_ISLANDS];

/* Flak shells */
static int flakx[MAX_FLAK], flaky[MAX_FLAK];
static unsigned char flakt[MAX_FLAK];

/* Beam (level >= 3) */
static unsigned char beam_on;
static int beam_y8;              /* 0..32000 (SKY * 8) */
static unsigned char beam_delay; /* 75 frames before creeping */
static unsigned char beam_hp;    /* 3..10 */
static int beam_mx;              /* motor x */

/* Ace duel & Giant */
static unsigned char duel_on;
static unsigned int duel_t;
static unsigned int behind_ace_t; /* until a bandit comes up from behind, */
static int bandit_x;              /* here; and until the next may */
static unsigned int bandit_rest;  /* in steps of two frames */
static unsigned char giant_on;
static unsigned int giant_hp, giant_max_hp;
static unsigned int giant_enter_t;
static unsigned int giant_die_t;
static int giant_x, giant_y;
static signed char giant_vx;
static unsigned char giant_bursts_done;
static unsigned int giant_fire_t;
static unsigned char giant_turrets;
static unsigned char t_row[MAX_TURRETS], t_col[MAX_TURRETS];
static unsigned char t_kind[MAX_TURRETS], t_hp[MAX_TURRETS];
static unsigned char t_lstate[MAX_TURRETS]; /* 0=idle, 1=charging, 2=burning */
static unsigned char ray_col;               /* where a laser shows, or 0 */
static unsigned int t_ltimer[MAX_TURRETS];

/* Level 7 over land */
static unsigned int land_t;
static unsigned char over_land;
static unsigned char inked; /* rows until all of the sea is white again */
static unsigned char
  coast_guns; /* of the sixteen behind the shore, those not shot */
static unsigned char land_rows;

#define STAMPS 3 /* the last is for the islands that fight */
static unsigned char on_kind[STAMPS], on_x[STAMPS], on_rows[STAMPS];

/* Frames until the next of each, and until the engine coughs */
enum { W_ATTACK, W_CRATE, W_BOAT, W_ISLAND, W_RAFT, W_BEAM, W_COUGH, WAITS };
static unsigned int wait_t[WAITS];

/* Last-spawned attack metadata (useful for play & inspection) */
static unsigned char
  last_atk_type; /* 0=form, 1=behind_ace, 2=pincer, 3=behind_pair */
static unsigned char last_atk_size;

/* ---- helpers ---- */

/* Where that is on the screen, kept on it. */
static int sky_to_sx(int x) {
  if (x < -432) x = -432;
  if (x > 4176) x = 4176;
  return ((unsigned int)(x + 432) >> 4) + 8;
}

static int sky_to_sy(int y) {
  static unsigned char v;
  if (y < 0) y = 0;
  if (y > 3754) y = 3754;
  v = (unsigned int)y >> 4;
  return 12 + v - (v >> 2);
}

/* A timer that is not off (0) has just run out. */
static unsigned char due(unsigned int *t) {
  return *t && --*t == 0;
}
/* The same for one that is looked at every second frame. */
#define DUE_2(t) (t && (t > 2 ? (t -= 2, 0) : !(t = 0)))

static unsigned char streak_mult(void) {
  return streak >= 45 ? 10 : 1 + streak / 5;
}

static unsigned char wingman_flies(void) {
  return two_player && w_lives && !w_respawn_t;
}

static unsigned char wingman_in_place(void) {
  int dx = bb_abs(px[1] - px[0]), dy = py[1] - py[0];
  return wingman_flies() && dx >= 150 && dx <= 700 && dy >= 50 && dy <= 500;
}

static unsigned char wingman_mult(void) {
  return !wingman_in_place() ? 1 : w_form_t >= 500 ? 3 : 2;
}

/* Rounds and health, over the sea at the bottom right. */
static void draw_gauges(void) {
  unsigned char i, n, y, color;
  static unsigned char *s, *k;
  n = ((ammo + 56u) * 9u) >> 9;
  color = ammo <= 50 ? BB_RED : BB_YELLOW;
  s = BB_SCREEN + 23 * 40 + 28;
  k = BB_COLOR + 23 * 40 + 28;
  for (y = 0; y < 2; ++y) {
    s[0] = y ? 8 : 1; /* AM and HP */
    s[1] = y ? 16 : 13;
    k[0] = k[1] = BB_WHITE;
    for (i = 0; i < 8; ++i) {
      s[2 + i] = i < n ? TILE_BAR : TILE_BAR_EMPTY;
      k[2 + i] = 8 | color; /* 8: in many colours */
    }
    s += 40;
    k += 40;
    n = health >= 5 ? 8 : health * 2 - 1;
    if (!health) n = 0;
    color = health <= 1 ? BB_RED : BB_GREEN;
  }
}

static unsigned char hud_due; /* the top bar is to be drawn again */

/* Several things may call for it in a step, and it takes a frame: drawn once, with the picture. */
static void hud(void) {
  hud_due = 1;
}

static void draw_hud(void) {
  unsigned char m = streak_mult();
  hud_due = 0;
  bb_purse(score / 10);
  bb_text(9, 0, m > 1 ? "X  " : "   ", BB_YELLOW);
  if (m > 1) bb_small(10, 0, m, BB_YELLOW);
  bb_text(14, 0, "L", BB_GREY);
  bb_num(15, 0, level, 1, BB_LIGHTGREY);
  bb_text(17, 0, "G", BB_CYAN);
  bb_num(18, 0, guns, 1, BB_WHITE);
  if (giant_on) {
    bb_text(21, 0, "B", BB_RED);
    bb_num(22, 0, giant_hp, 3, BB_WHITE);
  } else {
    bb_text(21, 0, "    ", BB_BLACK);
  }
  bb_hearts(35, lives, 3, 3, BB_RED);
  draw_gauges();
}

/* ---- waits ---- */

/* Until the next of something comes. */
static unsigned int next_wait(unsigned char what) {
  static const unsigned char secs[WAITS][2] = {
    {0, 0}, {14, 22}, {4, 8}, {24, 42}, {40, 60}, {75, 140}, {22, 45}};
  if (what == W_ATTACK) return bb_rnd_range(79 - 4 * level, 137 - 7 * level);
  if (what == W_CRATE && ammo < 100) return bb_rnd_range(5 * 50, 8 * 50);
  return bb_rnd_range(secs[what][0] * 50, secs[what][1] * 50);
}

static void wait_for(unsigned char what) {
  wait_t[what] = next_wait(what);
}

/* The first free place of n, or NO_PLACE. */
#define NO_PLACE 255
static unsigned char vacant(const unsigned char *taken, unsigned char n) {
  unsigned char i;
  for (i = 0; i < n; ++i)
    if (!taken[i]) return i;
  return NO_PLACE;
}

/* ---- spawners ---- */

static void clear_entities(void) {
  memset(live, 0, sizeof live);
  memset(pkind, PK_NONE, sizeof pkind);
  memset(drkind, DR_NONE, sizeof drkind);
  memset(islon, 0, sizeof islon);
  memset(form_alive, 0, sizeof form_alive);
  beam_on = duel_on = giant_on = giant_turrets = ray_col = 0;
  bandit_rest = 0;
  duel_t = behind_ace_t = giant_hp = giant_die_t = 0;
}

/* The plans of the flights, leg by leg: how long, in steps of two frames, and how much it turns in each, 4096 all the
 * way round. The last leg goes on for ever. */
#define PURSUES 127  /* it turns after the player */
#define AGAIN   -128 /* the plan starts over */
static const signed char legs[][2] = {
#define L_DIVE 0 /* down, and away to a side */
  {35, 0},       {33, 41},  {0, 0},
#define L_AWAY  2 /* straight on */
#define L_CROSS 3 /* in from a side and more and more down */
  {52, 0},       {28, -16}, {0, 0},
#define L_BACK 6 /* down and back up */
  {36, 0},       {45, 46},  {0, 0},
#define L_WEAVE 9
  {22, 0},       {15, 30},  {15, -30},     {0, 0},
#define L_PINCER 13 /* in from both sides */
  {30, 0},       {22, -18}, {0, 0},
#define L_BEHIND 16 /* up from behind */
  {60, 0},       {20, 16},  {0, 0},
#define L_CIRCLE 19
  {27, 0},       {110, 37}, {0, 0},
#define L_ACE 22
  {85, PURSUES}, {24, 60},  {0, 0},
#define L_BANDIT 25 /* the ace from behind */
  {75, 0},       {29, 60},  {60, PURSUES}, {0, 0},
#define L_DUEL 29
  {55, PURSUES}, {34, 60},  {25, 0},       {34, -60}, {1, AGAIN}};

/* The places in a formation: so far to the right of the leader and so far behind, in 30ths of the plane's own way of
 * counting, the sky's 4000 being 480. */
static const signed char slots[][2] = {
#define VIC 0 /* three, or five */
  {0, 0}, {-62, 50}, {62, 50},  {-124, 100}, {124, 100},
#define ECHELON 5 /* three, or two: a pair */
  {0, 0}, {62, 48},  {124, 95},
#define ABREAST 8
  {0, 0}, {-74, 0},  {74, 0},
#define FINGERS 11 /* four */
  {0, 0}, {-62, 48}, {67, 41},  {127, 86},
#define DIAMOND 15 /* four */
  {0, 0}, {-62, 48}, {62, 48},  {0, 96},
#define TRAIL 19
  {0, 0}, {0, 58},   {0, 116}};

static void fly_leg(unsigned char i, unsigned char leg) {
  signed char turn = legs[leg][1];
  epleg[i] = leg;
  epleg_t[i] = legs[leg][0];
  epturn[i] = epmir[i] && turn != PURSUES ? -turn : turn;
}

/* As fast as its kind flies, the way it is heading. */
static void head_on(unsigned char i) {
  static const unsigned char speed[4] = {0, 19, 21, 18};
  unsigned char a = ephead[i] >> 8, v = speed[pkind[i]];
  epvx[i] = bb_sinr(a, v);
  epvy[i] = bb_cosr(a, v);
}

/* One plane, straight on that way (256 is all the way round, 0 is down). */
static signed char spawn_plane(unsigned char kind, int x, int y,
                               unsigned char head, unsigned char hp,
                               unsigned char fid, unsigned char flags) {
  unsigned char i = vacant(pkind, MAX_PLANES);
  if (i == NO_PLACE) return -1;
  pkind[i] = kind;
  epx[i] = x;
  epy[i] = y;
  ephead[i] = head << 8;
  head_on(i);
  epmir[i] = epage[i] = eprest[i] = eproll[i] = 0;
  fly_leg(i, L_AWAY);
  ephp[i] = hp;
  epform[i] = fid;
  epflags[i] = flags;
  epband[i] = flags & F_BURNS ? NO_TARGET : (y >> 8) + 1;
  epburn[i] = epburst[i] = 0;
  epchain[i] = 1;
  epfire_t[i] = 40 + (bb_rnd() & 63);
  if (i >= plane_cap) plane_cap = i + 1;
  return i;
}

static unsigned char no_room; /* ... for the last attack */

/* n planes in formation fly a plan from here, if there is room for them; the leader's number or -1. */
static signed char spawn_flight(unsigned char kind, unsigned char form,
                                unsigned char n, int x, int y,
                                unsigned char head, unsigned char plan,
                                unsigned char mirror) {
  unsigned char i, extra = plan == L_DUEL ? 0 : bb_rnd() & 15;
  int s = bb_sin(head), c = bb_sin(head + 64), dx, dy;
  signed char at, first = -1;
  for (i = dx = 0; i < MAX_PLANES; ++i) dx += !pkind[i];
  no_room = dx < n;
  if (no_room) return -1;
  next_form_id = next_form_id % FORMS + 1;
  form_alive[next_form_id] = form_orig[next_form_id] = n;
  for (i = 0; i < n; ++i) {
    dx = slots[form + i][0];
    dy = slots[form + i][1];
    at =
      spawn_plane(kind, x - (dx * c >> 4) - (dy * s >> 4),
                  y + (dx * s >> 4) - (dy * c >> 4), head, 1, next_form_id, 0);
    epmir[at] = mirror;
    fly_leg(at, plan);
    epleg_t[at] += extra;
    if (!i) first = at;
  }
  return first;
}

static void spawn_drop(unsigned char kind, int x, int y) {
  unsigned char i = vacant(drkind, MAX_DROPS);
  if (i == NO_PLACE) return;
  drkind[i] = kind;
  if (i >= drop_cap) drop_cap = i + 1;
  drx[i] = x;
  dry[i] = y;
}

/* Something comes in at the top. */
static void bring_drop(unsigned char kind) {
  spawn_drop(kind, 400 + bb_rnd16() % 3200, 100);
}

static void bring_island(unsigned char sz, int x);

static void spawn_island(unsigned char sz, int x, int y) {
  unsigned char i = vacant(islon, MAX_ISLANDS);
  if (i == NO_PLACE) return;
  islon[i] = 1;
  if (i >= isl_cap) isl_cap = i + 1;
  islsize[i] = sz;
  islx[i] = x;
  isly[i] = y;
  islhp[i] = ISL_HP[sz];
  islfire[i] = 40;
  if (sz != ON_LAND) bring_island(sz, x);
}

static void spawn_beam(void) {
  if (level < 3 || beam_on) return;
  beam_on = 1;
  beam_y8 = 0;
  beam_delay = 75;
  bb_sfx(SFX_LASER);
  beam_hp = 3 + (bb_rnd() & 7);
  beam_mx = 800 + bb_rnd16() % 2400;
}

/* Down past where the player is now. */
static void spawn_dive(unsigned char kind, unsigned char form,
                       unsigned char n) {
  int x = 750 + bb_rnd() * 10;
  spawn_flight(kind, form, n, x, -580, bb_clamp((px[0] - x) / 86, -14, 14),
               L_DIVE, x > SKY / 2);
}

/* Eight letters in the bar for a second. */
static void call_out(const char *s) {
  called = s;
  call_t = 50;
}

/* In from a side, flat and high or turning down. */
static void spawn_crossing(unsigned char kind, unsigned char form,
                           unsigned char n, unsigned char high) {
  unsigned char left = bb_rnd() & 1, a = high ? 55 : 39 + bb_rnd() % 10;
  spawn_flight(kind, form, n, left ? -580 : SKY + 580, 100 + bb_rnd() * 3,
               left ? a : -a, high ? L_AWAY : L_CROSS, !left);
}

/* Down from somewhere at the top, and then what the plan says. */
static signed char spawn_above(unsigned char kind, unsigned char form,
                               unsigned char n, unsigned char plan) {
  int x = 900 + bb_rnd() * 9;
  return spawn_flight(kind, form, n, x, -580, 0, plan, x > SKY / 2);
}

/* The planes the fight opens with. */
static void spawn_opening(void) {
  spawn_dive(PK_FIGHTER, VIC, 3);
  spawn_crossing(PK_RAIDER, ECHELON, 2, 1);
  if (level > 1) spawn_dive(PK_FIGHTER, ECHELON, 2);
}

static void spawn_attack(void) {
  static const unsigned char most[4] = {179, 204, 230, 255};
  unsigned char r =
    (unsigned int)bb_rnd() * most[level > 3 ? 3 : level - 1] >> 8;
  unsigned char coin = bb_rnd() & 1, left;
  last_atk_type = 0;
  last_atk_size = 3;
  if (r < 51) {
    if (level > 1 && coin) {
      last_atk_size = 4;
      spawn_dive(PK_FIGHTER, bb_rnd() & 1 ? FINGERS : DIAMOND, 4);
    } else {
      spawn_dive(PK_FIGHTER, VIC, 3);
    }
  } else if (r < 77) {
    last_atk_size = 2;
    spawn_dive(PK_FIGHTER, ECHELON, 2);
  } else if (r < 102) {
    spawn_crossing(PK_RAIDER, coin ? ECHELON : ABREAST, 3, 0);
  } else if (r < 128) {
    spawn_above(PK_RAIDER, VIC, 3, L_BACK);
  } else if (r < 158) {
    last_atk_size = 1;
    if (level > 1 && coin && !bandit_rest) { /* one is called from behind */
      last_atk_type = 1;
      behind_ace_t = 75;
      bandit_rest = 660;
      bandit_x = px[0] + (px[0] < SKY / 2 ? 580 : -580);
      call_out("BEHIND! ");
    } else {
      spawn_above(PK_ACE, VIC, 1, L_ACE);
    }
  } else if (r < 179) {
    last_atk_size = 2;
    spawn_crossing(PK_FIGHTER, ECHELON, 2, 1);
  } else if (r < 204) {
    left = bb_rnd() & 1;
    r = bb_rnd() % 3;
    if (!r) last_atk_size = 2;
    spawn_flight(coin ? PK_FIGHTER : PK_RAIDER,
                 !r       ? ECHELON
                 : r == 1 ? TRAIL
                          : VIC,
                 last_atk_size, 1200 + bb_rnd() * 6, -580, left ? -14 : 14,
                 L_WEAVE, !left);
  } else if (r < 217) {
    last_atk_type = last_atk_size = 2;
    spawn_flight(PK_RAIDER, ECHELON, 2, -500, 100, 41, L_PINCER, 0);
    spawn_flight(PK_RAIDER, ECHELON, 2, SKY + 500, 100, -41, L_PINCER, 1);
  } else if (r < 225) {
    spawn_above(PK_RAIDER, coin ? TRAIL : VIC, 3, L_CIRCLE);
  } else if (coin) {
    last_atk_size = 2;
    last_atk_type = 3;
    left = px[0] < SKY / 2;
    spawn_flight(PK_FIGHTER, ECHELON, 2, left ? 2880 : 1120, SKY + 580, 128,
                 L_BEHIND, !left);
  } else {
    last_atk_size = 5;
    spawn_dive(PK_FIGHTER, VIC, 5);
  }
}

/* The ace from behind, beside the player: it passes, turns and comes back. */
static void spawn_bandit(void) {
  signed char i = spawn_flight(PK_ACE, VIC, 1, bandit_x, SKY + 500, 128,
                               L_BANDIT, bandit_x < SKY / 2);
  if (i >= 0) epflags[i] = F_BEHIND;
}

/* The lone ace of the level. */
static void spawn_duel(void) {
  unsigned char left = px[0] < SKY / 2;
  signed char i;
  duel_on = 1;
  duel_t = 1250;
  while ((i = spawn_flight(PK_ACE, VIC, 1, left ? 2800 : 1200, -300, 0, L_DUEL,
                           left)) < 0)
    pkind[bb_rnd() % MAX_PLANES] = PK_NONE; /* one makes room */
  epflags[i] = F_DUEL;
  ephp[i] = 8 + 8 * guns;
}

static unsigned char giant_burst_interval(void) {
  return level < LEVELS ? 28 : giant_hp * 2 <= giant_max_hp ? 12 : 24;
}

static void size_giant(unsigned char big) {
  bb_spr_size(SLOT_GIANT, big, big);
  bb_spr_size(SLOT_GIANT + 1, big, big);
}

static char giant_name[9]; /* in the middle of its 8 columns */
static unsigned char giant_ways, giant_guns;
static void spawn_giant(void) {
  unsigned char i;
  unsigned char x, y;
  const unsigned char *t = BB_SPARE + 40 * GIANT_TOP + GIANT_LEFT;
  const char *name = room_giant[LEVEL_ROOM];
  duel_on = 0;
  giant_on = 1;
  giant_max_hp = giant_hp = room_hits[LEVEL_ROOM];
  giant_ways = 0;
  if (room_fans[LEVEL_ROOM]) giant_ways = BM_FAN;
  if (room_aims[LEVEL_ROOM]) giant_ways |= BM_AIM;
  if (room_sweeps[LEVEL_ROOM]) giant_ways |= BM_SWEEP;
  if (room_curtains[LEVEL_ROOM]) giant_ways |= BM_CURTAIN;
  memset(giant_name, ' ', 8);
  i = strlen(name);
  if (i <= 8) memcpy(giant_name + (8 - i) / 2, name, i);
  giant_enter_t = 200;
  giant_x = SKY / 2;
  giant_y = 200;
  giant_vx = 12;
  giant_bursts_done = 0;
  giant_fire_t = giant_burst_interval();
  i = giant_guns = 0;
  for (y = 1; y <= GIANT_HEIGHT; ++y, t += 40 - GIANT_WIDTH)
    for (x = 1; x <= GIANT_WIDTH; ++x, ++t) {
      if ((*t != TILE_MAP_GUN && *t != TILE_MAP_LASER) || i >= MAX_TURRETS)
        continue;
      t_row[i] = y;
      t_col[i] = x;
      t_kind[i] = TK_LASER;
      if (*t == TILE_MAP_GUN) {
        t_kind[i] = TK_GUN;
        ++giant_guns;
      }
      t_hp[i] = t_kind[i] == TK_LASER ? 30 : 16;
      t_lstate[i] = 0;
      t_ltimer[i] = i & 1 ? 150 : 277; /* two of them take turns */
      ++i;
    }
  giant_turrets = i;
  size_giant(1);
}

static void spawn_enemy_shot(int x, int y, signed char vx, signed char vy) {
  unsigned char i = vacant(eson, MAX_ESHOTS);
  if (i == NO_PLACE) return;
  eson[i] = 1;
  esx[i] = x;
  esy[i] = y;
  esvx[i] = vx;
  esvy[i] = vy;
}

/* A flak gun shells the place where the plane is, unless it is near. */
static void try_fire_flak(int gx, int gy) {
  long dx = bb_abs(px[0] - gx), dy = bb_abs(py[0] - gy);
  unsigned char i;
  if (dx * dx + dy * dy < 1440000L) return;
  i = vacant(flakon, MAX_FLAK);
  if (i == NO_PLACE) return;
  flakon[i] = 1;
  flakx[i] = px[0];
  flaky[i] = py[0];
  flakt[i] = 50;
}

/* ---- player damage, wingman, pickups ---- */

/* The sea; its dark parts turn red when a plane is hit. */
static unsigned char sea_ink;
static void sea(unsigned char ink) {
  sea_ink = ink;
  bb_split_mc(1, 1, BB_BLUE, ink, BB_BLACK, BB_LIGHTBLUE);
}

/* The player's plane as it leaves the carrier. */
static void refit(void) {
  health = 5;
  ammo = 400;
  airspeed = 1000;
  stall_hold = stalling = 0;
}

static void wingman_beside(void) {
  px[1] = px[0] + 300;
  py[1] = py[0] + 200;
}

static void refit_wingman(void) {
  w_health = 5;
  w_respawn_t = w_form_t = w_pay_t = 0;
  w_hurt_t = 75;
  wingman_beside();
}

static void start_level(unsigned char lv) {
  unsigned char i;
  level = lv;
  bb_spr_all_hide();
  size_giant(0);
  bb_room(ROOM_SEA);
  bb_room_get(LEVEL_ROOM, BB_SPARE); /* for spawn_giant() */
  inked = 25;
  bb_colors(BB_BLACK, BB_BLUE, BB_BLACK, BB_LIGHTBLUE);
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  sea(BB_BLACK);
  bb_splits_on(2);
  said = 0;
  bb_music(SONG_RAID);

  clear_entities();
  state = ST_TAKEOFF;
  refit();
  if (guns > 1) --guns;
  if (w_guns > 1) --w_guns;
  px[0] = SKY / 2;
  py[0] = 3200;
  wingman_beside();
  fire_cd = break_t[0] = break_t[1] = tap_t[0] = tap_t[1] = 0;
  over_land = coast_guns = 0;
  takeoff_t = hurt_t = respawn_t = break_cd[0] = break_cd[1] = 0;
  level_kills = cough_dur = 0;
  scroll_t = 5;
  memset(on_rows, 0, sizeof on_rows);

  wait_t[W_COUGH] = 25 * 50;
  land_t = level == LEVELS ? 25 * 50 + 25 : 0;
  for (i = W_ATTACK; i <= W_BEAM; ++i) wait_for(i);

  hud();
}

static void join_wingman(void) {
  if (two_player) return;
  two_player = 1;
  w_lives = 3;
  w_guns = guns;
  refit_wingman();
}

/* The words of the end stand on three rows of clear sea; what was there comes back when it goes on. */
#define END_ROWS (11 * 40)
static unsigned char under_words[120], under_inks[120];

static void game_ends(unsigned char how) {
  static unsigned char y;
  state = how;
  for (y = SLOT_SHOT; y < 8; ++y) bb_spr_hide(y); /* clear of the words */
  memcpy(under_words, BB_SCREEN + END_ROWS, 120);
  memcpy(under_inks, BB_COLOR + END_ROWS, 120);
  for (y = 11; y < 14; ++y) bb_text(9, y, "                     ", BB_WHITE);
  best_was = best;
  if (score > best) best = score;
}

static void lose_life(void) {
  if (invuln_cheat) return;
  --lives;
  health = 0;
  streak = stall_hold = stalling = 0;
  sea(BB_RED);
  bb_sfx(SFX_BOOM);
  if (lives) {
    respawn_t = 80;
  } else {
    game_ends(ST_CONTINUE);
    cont_t = 9 * 50;
  }
  hud();
}

/* Two planes that break together cannot be hit. */
static unsigned char both_break(void) {
  return two_player && break_t[0] && break_t[1];
}

static void hit_player(unsigned char lethal) {
  if (won || invuln_cheat || respawn_t || hurt_t || state != ST_PLAY ||
      both_break())
    return;
  streak = 0;
  if (lethal || health <= 1) {
    lose_life();
    return;
  }
  --health;
  if (guns > 2) --guns;
  hurt_t = 55;
  sea(BB_RED);
  bb_sfx(SFX_BOOM);
  hud();
}

static void hit_wingman(unsigned char lethal) {
  if (!wingman_flies() || w_hurt_t || both_break()) return;
  bb_sfx(SFX_BOOM);
  if (lethal || w_health <= 1) {
    w_health = w_form_t = 0;
    if (--w_lives) w_respawn_t = 150;
    return;
  }
  --w_health;
  if (w_guns > 2) --w_guns;
  w_hurt_t = 55;
}

static void collect_pickup(unsigned char kind) {
  unsigned char m = streak_mult();
  if (kind == DR_CRATE) {
    ammo = ammo > 250 ? 400 : ammo + 150;
    call_out("AMMO UP ");
  } else if (kind == DR_GUN) {
    if (guns < 5) ++guns;
    if (w_guns < 5) ++w_guns;
    score += guns * 30;
  } else if (kind == DR_REPAIR) {
    health = health > 3 ? 5 : health + 2;
  } else if (kind == DR_MEDAL) {
    score += 100u * level * m * m;
    call_out(" MEDAL! ");
  } else { /* a raft */
    score += m * m * 150;
  }
  bb_sfx(kind == DR_MEDAL ? SFX_MEDAL : SFX_PICKUP);
  hud();
}

/* Something is shot to pieces. */
static void destroyed(unsigned int pts) {
  score += pts;
  bb_sfx(SFX_BOOM);
  hud();
}

/* A plane is shot down, or set on fire by one that burns: `chain` is how many
 * went before it then. */
static void kill_plane(unsigned char i, unsigned char chain) {
  static const unsigned char worth[4] = {0, 20, 30, 50};
  unsigned char kind = pkind[i], fid = epform[i], was = epflags[i];
  unsigned int m = level * streak_mult(),
               pts = worth[kind] * m * wingman_mult();

  if (was & F_BEHIND) {
    pts += m * 400;
    call_out("SPLASH 1");
  }
  if (was & F_DUEL) pts += m * 600;
  epchain[i] = ++chain;
  if (chain > 1) /* (more than an int holds, for a long one late in the game) */
    score += (unsigned long)m * (chain * chain * 100);
  if (++streak % 15 == 0) { /* comes down on the far side */
    spawn_drop(DR_MEDAL, px[0] < SKY / 2 ? SKY - 600 : 600, 100);
    call_out("A MEDAL!");
    bb_sfx(SFX_MEDAL);
  }
  ++level_kills;
  if (fid && form_alive[fid] && --form_alive[fid] == 0 && form_orig[fid] > 1) {
    pts += m * form_orig[fid] * 50; /* the whole formation */
    call_out("FLIGHT! ");
  }

  if (kind == PK_ACE)
    spawn_drop(DR_GUN, epx[i], epy[i]);
  else if (bb_rnd() < 15)
    spawn_drop(DR_REPAIR, epx[i], epy[i]);

  epflags[i] = F_BURNS;
  epband[i] = NO_TARGET;
  epburn[i] = 0;
  epvx[i] = 0;
  epvy[i] = 28;
  if (was & F_DUEL) {
    pkind[i] = PK_NONE;
    spawn_giant();
  }
  destroyed(pts);
}

/* One round in twelve glances off. */
static unsigned char hit_plane_by_shot(unsigned char i) {
  if (bb_rnd() < 21) return 0;
  if (ephp[i] > 1)
    --ephp[i];
  else
    kill_plane(i, 0);
  return 1;
}

static void start_break(unsigned char p, signed char dir) {
  if (break_cd[p] || break_t[p]) return;
  break_t[p] = BREAK_DUR;
  break_dir[p] = dir;
  break_cd[p] = BREAK_CD;
}

static void fire_volley(void) {
  unsigned char n, i;
  int spread;
  if (!ammo) return;
  --ammo;
  n = GUN_ROUNDS[guns - 1];
  fire_cd = GUN_CD[guns - 1];

  for (i = 0; i < MAX_PLANES;
       ++i) { /* aces see some of it coming, half on SHARP */
    if (pkind[i] != PK_ACE || epflags[i] & F_BURNS) continue;
    if (bb_rnd() >= bb_by_ai(77, 141, 205)) continue;
    if (eprest[i] || !NEAR(px[0], epx[i], 300)) continue;
    eprest[i] = ACE_REST;
    eproll[i] = px[0] > epx[i] ? -10 : 10;
  }

  spread = (n - 1) * -30;
  for (i = 0; i < MAX_PSHOTS && n; ++i) {
    if (pson[i]) continue;
    pson[i] = 1;
    psx[i] = px[0] + spread;
    psy[i] = py[0] - 80;
    psvx[i] = spread / 20;
    spread += 60;
    --n;
  }
  bb_sfx(SFX_GUN);
  draw_gauges();
}

static void hit_giant_body(void) {
  if (giant_die_t || --giant_hp) return;
  giant_die_t = 100;
  won = level == LEVELS;
  destroyed(won ? 5500 : 500 * level);
}

static void hit_turret(unsigned char i) {
  if (--t_hp[i]) return;
  destroyed(t_kind[i] == TK_LASER ? 900 : 300);
}

/* Where a turret is above the sea: each column of the plan is 60 wide. */
static int turret_x(unsigned char i) {
  return giant_x + (t_col[i] - 11) * 60;
}

static void hit_beam_motor(void) {
  if (--beam_hp) return;
  beam_on = 0;
  destroyed(300 * level);
}

/* ---- ocean / land background ---- */

/* What comes in at the top, a row at a time from its lowest: a run of tiles, row by row. */
enum { ST_CLOUD, ST_SMALL_CLOUD, ST_ISLAND, ST_SMALL_ISLAND };
static const unsigned char st_tile[4] = {TILE_CLOUD, TILE_SMALL_CLOUD,
                                         TILE_ISLAND, TILE_SMALL_ISLAND};
static const unsigned char st_wide[4] = {12, 7, 10, 6},
                           st_high[4] = {4, 3, 5, 3};
static void bring(unsigned char i, unsigned char kind, unsigned char x) {
  on_kind[i] = kind;
  on_x[i] = x;
  on_rows[i] = st_high[kind];
}

/* An island that fights, its middle over sky x. */
static void bring_island(unsigned char sz, int x) {
  bring(2, sz ? ST_ISLAND : ST_SMALL_ISLAND,
        (((x >> 4) + 47) >> 3) - (sz ? 5 : 3));
}

/* The next row is made here ahead of time, then copied to the screen. */
static unsigned char top_tiles[40], top_inks[40], top_made;

static void sea_tile(unsigned char x, unsigned char t) {
  if (x >= 40) return;
  top_tiles[x] = t;
  top_inks[x] = bb_tile_color[t];
}

#define ROW_1                                                                  \
  -213 /* the middle of the screen's row 1 in the sky; a row is 170 */
static void make_top_row(void) {
  static unsigned char at[2] = {4, 24}; /* the dark swells drift about */
  static unsigned char field[5], lot;   /* the land's, and rows to its end */
  static unsigned char i, x, n, t, r;
  top_made = 1;
  if (over_land) {
    inked = 25;
    n = !lot; /* a hedge from left to right, or a street */
    if (n) {
      lot = giant_on ? 4 : 5 + (bb_rnd() & 3);
      for (i = 0; i < 5; ++i) field[i] = TILE_FIELD + (bb_rnd() & 3);
    }
    --lot;
    for (x = 0; x < 40; ++x) {
      if (giant_on) /* it is fought over the city */
        t = n || !(x & 3) ? TILE_STREET : TILE_ROOF + (field[x >> 3] & 1);
      else
        t = n || (x & 7) == 7 ? TILE_HEDGE : field[x >> 3];
      sea_tile(x, t);
    }
    /* Flak guns: a belt of them behind the shore, and one here and there farther on */
    if (++land_rows < 50 ? land_rows % 3 == 0 : bb_rnd() < 21) {
      if (land_rows >= 50) land_rows = 50;
      x = 2 + bb_rnd() % 36;
      sea_tile(x, TILE_FLAK_GUN);
      spawn_island(ON_LAND, (x * 8 - 43) * 16, ROW_1 - 170);
    }
    return;
  }
  memset(top_tiles, 32, 40);
  memset(top_inks, BB_WHITE | 8, 40);
  for (i = 0; i < 2; ++i) {
    r = bb_rnd();
    x = at[i] + (r & 3) - (r >> 2 & 3); /* past the left is past the right */
    if (x >= 38 && x < 200) x = 0;
    at[i] = x;
    sea_tile(x, TILE_SWELL_LEFT);
    for (n = 3 + (r >> 5); n; --n) sea_tile(++x, TILE_SWELL);
    sea_tile(++x, TILE_SWELL_RIGHT);
  }
  sea_tile(bb_rnd() & 63, TILE_SPRAY);
  for (i = STAMPS; i--;) { /* clouds over islands */
    if (!on_rows[i]) {
      if (i == 2 || on_rows[2] || (r = bb_rnd()) & 7) continue;
      x = bb_rnd() % 44 - 6;
      /* not over a cloud still coming in: it would cut it off */
      if (on_rows[i ^ 1] && (unsigned char)(x - on_x[i ^ 1] + 12) < 25)
        continue;
      bring(i, r & 8 ? ST_CLOUD : ST_SMALL_CLOUD, x);
    }
    r = on_kind[i];
    if (r >= ST_ISLAND) inked = 25;
    x = on_x[i];
    n = st_wide[r];
    t = st_tile[r] + --on_rows[i] * n;
    for (; n; --n) sea_tile(x++, t++);
  }
}

/* ---- per-frame updates ---- */

static unsigned char joy, fresh; /* player 1's stick, and what is new on it */

static void read_stick(void) {
  if (!two_player && bb_join2()) join_wingman();
  joy = two_player ? bb_joy1_now : bb_joy_now;
  fresh = two_player ? bb_joy1_now & ~bb_joy1_was : bb_joy_now & ~bb_joy_was;
}

/* Two taps the same way within 10 frames: the plane breaks. */
static void taps(unsigned char p, unsigned char now) {
  if (break_cd[p]) --break_cd[p];
  if (tap_t[p]) --tap_t[p];
  now &= BB_LEFT | BB_RIGHT;
  if (!now) return;
  if (tap_t[p] && tap_dir[p] == now) {
    start_break(p, now & BB_LEFT ? -1 : 1);
    tap_t[p] = 0;
  } else {
    tap_dir[p] = now;
    tap_t[p] = 10;
  }
}

static int within(int v, int low) {
  return v < low ? low : v > SKY - 100 ? SKY - 100 : v;
}

static signed char tilt
  [2]; /* how far each ship has rolled into its turn, to the right: 4 in a slide, 8 in a
                               break */

static void steer(unsigned char p, unsigned char stick) {
  int x = px[p];
  signed char way = 0;
  if (break_t[p]) {
    way = break_dir[p];
    x += way * break_speed;
    way <<= 1;
    --break_t[p];
  } else {
    if (stick & BB_LEFT) {
      x -= steer_speed;
      --way;
    }
    if (stick & BB_RIGHT) {
      x += steer_speed;
      ++way;
    }
  }
  way <<= 2;
  if (tilt[p] < way) tilt[p] += 2;
  if (tilt[p] > way) tilt[p] -= 2;
  px[p] = within(x, 100);
}

/* The picture of a ship rolled that far. */
static unsigned char ship_image(unsigned char p) {
  return SPR_FIGHTER_L2 + ((unsigned char)(tilt[p] + 10) >> 2);
}

/* The speed goes a step towards `want`. */
static void throttle(int want, unsigned char step) {
  if (bb_abs(airspeed - want) <= step)
    airspeed = want;
  else
    airspeed += airspeed < want ? step : -step;
}

static void update_wingman(void) {
  taps(1, bb_joy2_now & ~bb_joy2_was);
  if (w_hurt_t) --w_hurt_t;
  if (due(&w_respawn_t)) refit_wingman();
  if (!wingman_flies()) return;
  if (!break_t[1]) {
    if (bb_btn2(BB_UP)) py[1] -= 30;
    if (bb_btn2(BB_DOWN)) py[1] += 30;
    py[1] = within(py[1], 400);
  }
  steer(1, bb_joy2_now);
  if (!wingman_in_place()) {
    if (++w_slip_t < 30) return;
    w_slip_t = 30;
    w_form_t = w_pay_t = 0;
    return;
  }
  w_slip_t = 0;
  if (w_form_t < 600) ++w_form_t;
  if (++w_pay_t < 100) return;
  w_pay_t = 0;
  score += level * 40;
  hud();
}

static void update_controls(void) {
  read_stick();
  taps(0, fresh);
  if (!respawn_t && !stalling) steer(0, joy);

  if (cough_dur) { /* the engine coughs: no throttle */
    --cough_dur;
    if (airspeed > 500) throttle(500, 25);
    stall_hold = stalling = 0;
  } else if (!respawn_t) {
    if (stalling) {
      if (++stall_t >= 70) lose_life();
    } else if (joy & BB_DOWN && !(joy & BB_UP)) {
      throttle(500, 18);
      if (++stall_hold >= 75) {
        stalling = 1;
        stall_t = 0;
      }
    } else {
      stall_hold = 0;
      if (joy & BB_UP)
        throttle(1500, 18);
      else
        throttle(1000, 15);
    }
  }

  if (fire_cd) --fire_cd;
  /* (a plane that is safe has no guns either: it would gain by being hit) */
  if (joy & BB_FIRE && !fire_cd && !respawn_t && !hurt_t && !stalling)
    fire_volley();
  if (two_player) update_wingman();
}

static short x, y; /* where the round being moved is */

/* v = a[k / 2], and back: a byte at a time, for cc65 is slow at arrays of more than bytes. */
#define BYTE(p, n) ((unsigned char *)(p) + (n))
#define GET(v, a, k)                                                           \
  (BYTE(&v, 0)[0] = BYTE(a, 0)[k], BYTE(&v, 1)[0] = BYTE(a, 1)[k])
#define PUT(v, a, k)                                                           \
  (BYTE(a, 0)[k] = BYTE(&v, 0)[0], BYTE(a, 1)[k] = BYTE(&v, 1)[0])
/* It goes two frames' way, `by` in each. */
#define GO(v, a, k, by) (GET(v, a, k), v += by, v += by, PUT(v, a, k))

/* It hits something. */
static unsigned char round_hits(void) {
  static unsigned char j, band;
  static int off;
  band = (y >> 8) + 2;
  for (j = 0; j < plane_cap; ++j) {
    if ((unsigned char)(band - epband[j]) > 2 || !pkind[j]) continue;
    off = y - epy[j] + 160;
    if ((unsigned int)off >= 320 || epflags[j] & F_BURNS ||
        !NEAR(x, epx[j], 160))
      continue;
    hit_plane_by_shot(j);
    return 1;
  }
  for (j = 0; j < drop_cap; ++j) {
    if (drkind[j] != DR_BOAT || !NEAR(y, dry[j], 160) || !NEAR(x, drx[j], 160))
      continue;
    drkind[j] = DR_NONE;
    destroyed(40 * level);
    return 1;
  }
  --band;
  for (j = 0; j < isl_cap; ++j) {
    if (!islon[j] ||
        (unsigned char)(band - BYTE(isly, 1)[(unsigned char)(j << 1)]) > 2)
      continue;
    if (!NEAR(y, isly[j], 200) ||
        !NEAR(x, islx[j], islsize[j] == ON_LAND ? 130U : 240U))
      continue;
    if (--islhp[j] == 0) {
      islon[j] = 0;
      destroyed(ISL_PTS[islsize[j]]);
      if (islsize[j] == ON_LAND) {
        if (coast_guns) --coast_guns;
        bb_set_tile((islx[j] / 16 + 47) >> 3, (isly[j] - ROW_1) / 170 + 1,
                    TILE_CRATER);
      }
    }
    return 1;
  }
  if (beam_on && NEAR(x, beam_mx, 160) && NEAR(y, beam_y8 >> 3, 160)) {
    hit_beam_motor();
    return 1;
  }
  if (!giant_on || giant_die_t || !NEAR(y, giant_y, 300) ||
      !NEAR(x, giant_x, 600))
    return 0;
  for (j = giant_turrets; j--;) { /* the turrets shield what is behind them */
    if (!t_hp[j] || !NEAR(x, turret_x(j), 40)) continue;
    hit_turret(j);
    return 1;
  }
  hit_giant_body();
  return 1;
}

/* Rounds go every second frame, twice as far. */
static void update_pshots(void) {
  static unsigned char i, k;
  static signed char v;
  for (i = 0; i < MAX_PSHOTS; ++i) {
    if (!pson[i]) continue;
    k = i << 1;
    GET(x, psx, k);
    v = psvx[i];
    if (v) {
      x += v;
      x += v;
      PUT(x, psx, k);
    }
    GET(y, psy, k);
    y -= 200;
    PUT(y, psy, k);
    if (y < 0 || (unsigned int)x > SKY || round_hits()) pson[i] = 0;
  }
}

static void update_eshots(void) {
  static unsigned char i, k, near_player;
  static signed char v;
  near_player = (py[0] >> 8) + 1;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!eson[i]) continue;
    k = i << 1;
    v = esvx[i];
    GO(x, esx, k, v);
    v = esvy[i];
    GO(y, esy, k, v);
    if ((unsigned int)y > SKY || (unsigned int)x > SKY) {
      eson[i] = 0;
    } else if ((unsigned char)(near_player - (unsigned char)(y >> 8)) <= 2 &&
               !respawn_t && NEAR(y, py[0], 120) && NEAR(x, px[0], HIT_HALF)) {
      eson[i] = 0;
      hit_player(0);
    } else if (two_player && NEAR(y, py[1], 120) && NEAR(x, px[1], HIT_HALF) &&
               wingman_flies()) {
      eson[i] = 0;
      hit_wingman(0);
    }
  }
}

/* A burning plane falls, and for the first part of it sets others on fire. */
static void fall(unsigned char i) {
  static unsigned char j, band;
  epy[i] += epvy[i] + epvy[i];
  if (epburn[i] < BURN_CHAIN) {
    band = BYTE(epy, 1)[(unsigned char)(i << 1)] + 2;
    for (j = 0; j < plane_cap; ++j) {
      if ((unsigned char)(band - epband[j]) > 2) continue; /* or it burns */
      if (pkind[j] && NEAR(epy[i], epy[j], 200) && NEAR(epx[i], epx[j], 200))
        kill_plane(j, epchain[i]);
    }
  }
  if ((epburn[i] += 2) >= BURN_DUR) pkind[i] = PK_NONE;
}

/* The way from plane i to a player, turned like a heading. */
static unsigned char way_to(unsigned char i, unsigned char p) {
  return 64 - bb_atan2(py[p] - epy[i], px[p] - epx[i]);
}

/* Frames until a plane's guns may fire again. */
static unsigned char gun_rest(unsigned char kind) {
  return ((kind == PK_ACE ? 40 : 60) + (bb_rnd() & 63)) * bb_by_ai(11, 8, 6) /
         (7 + level);
}

/* A plane fires bursts from both its guns, straight on, when the player is in front of it and it flies down. */
static void fire_plane(unsigned char i) {
  static unsigned char a;
  static int s, c, vx, vy;
  a = ephead[i] >> 8;
  if (epburst[i]) {
    s = bb_sin(a);
    c = bb_sin(a + 64);
    vx = bb_sinr(a, 34);
    vy = bb_cosr(a, 34);
    spawn_enemy_shot(epx[i] + s + c, epy[i] + c - s, vx, vy);
    spawn_enemy_shot(epx[i] + s - c, epy[i] + c + s, vx, vy);
    epfire_t[i] = 4;
    if (--epburst[i]) return;
  } else if ((unsigned char)(a + 52) < 104 &&
             (unsigned char)(way_to(i, wingman_flies() && i & 1) - a + 18) <
               37) {
    epburst[i] = 3 + ((level - 1) >> 1);
    return;
  }
  epfire_t[i] = gun_rest(pkind[i]);
}

/* The next leg of its plan. */
static void next_leg(unsigned char i) {
  unsigned char leg = epleg[i] + 1;
  fly_leg(i, legs[leg][1] == AGAIN ? L_DUEL : leg);
}

/* How much it turns to come at the player. */
static signed char pursue(unsigned char i) {
  static int by, dx, dy;
  dx = (px[0] - epx[i]) >> 6;
  dy = (py[0] - epy[i]) >> 6;
  if (dy < 5) dy = 5;
  by = ephead[i] >> 8;
  dx = dx * bb_sin(by + 64) - dy * bb_sin(by);
  /* (it went straight on while still nine degrees off, and its rounds passed) */
  return dx > 300 ? 60 : dx > 90 ? 20 : dx < -300 ? -60 : dx < -90 ? -20 : 0;
}

static void update_planes(void) {
  static unsigned char i, k, fid, near_player;
  static signed char by;
  near_player = (py[0] >> 8) + 2;
  while (plane_cap && !pkind[plane_cap - 1]) --plane_cap;
  for (i = 0; i < plane_cap; ++i) {
    if (!pkind[i]) continue;
    if (epflags[i] & F_BURNS) {
      fall(i);
      continue;
    }
    if (epage[i] < 255) ++epage[i];
    if (eprest[i]) --eprest[i];
    if (epleg_t[i] && !--epleg_t[i]) next_leg(i);
    by = epturn[i];
    if (by) {
      if (by == PURSUES) by = pursue(i);
      ephead[i] += by << 4;
      head_on(i);
    }
    if (eproll[i]) {
      epx[i] += eproll[i] > 0 ? 56 : -56;
      eproll[i] += eproll[i] > 0 ? -1 : 1;
    }
    k = i << 1;
    by = epvx[i];
    GO(x, epx, k, by);
    by = epvy[i];
    GO(y, epy, k, by);
    epband[i] = fid = (y >> 8) + 1;
    if (epage[i] > 50 && (epage[i] & 3) == 3 && !(epflags[i] & F_DUEL) &&
        ((unsigned int)(y + 600) > SKY + 1200 ||
         (unsigned int)(x + 1000) > SKY + 2000)) {
      fid = epform[i];
      if (fid && form_alive[fid]) {
        form_orig[fid] = 0; /* one got away: no bonus */
        --form_alive[fid];
      }
      pkind[i] = PK_NONE;
      continue;
    }
    if (epfire_t[i] > 2)
      epfire_t[i] -= 2;
    else
      fire_plane(i);
    if ((unsigned char)(near_player - fid) <= 2 && !respawn_t &&
        NEAR(y, py[0], 200) && NEAR(x, px[0], 200)) {
      pkind[i] = PK_NONE;
      hit_player(0);
    }
  }
}

/* A laser is idle for 3 s, charges for 1.3 s and burns for 0.8 s. */
static void update_laser(unsigned char i) {
  static const unsigned char lasts[3] = {150, 65, 40};
  if (t_lstate[i] == 2 && !respawn_t && py[0] > giant_y &&
      NEAR(px[0], turret_x(i), 100))
    hit_player(1);
  if (t_ltimer[i] && --t_ltimer[i]) return;
  t_lstate[i] = (t_lstate[i] + 1) % 3;
  if (t_lstate[i]) bb_sfx(t_lstate[i] == 1 ? SFX_LASER : SFX_BOOM);
  t_ltimer[i] = lasts[t_lstate[i]];
}

/* Where a laser is going to burn, or burns: a column of the sea, from the giant down. What it covers is kept. */
#define RAY_TOP  9
#define RAY_ROWS 14
static unsigned char under[RAY_ROWS], under_ink[RAY_ROWS];

static void hide_ray(void) {
  static unsigned char *s, *k;
  unsigned char i;
  if (!ray_col) return;
  s = BB_SCREEN + RAY_TOP * 40 + ray_col;
  k = BB_COLOR + RAY_TOP * 40 + ray_col;
  for (i = 0; i < RAY_ROWS; ++i) {
    *s = under[i];
    *k = under_ink[i];
    s += 40;
    k += 40;
  }
  ray_col = 0;
}

static void show_ray(unsigned char col, unsigned char look) {
  static unsigned char *s, *k;
  static unsigned char looked;
  unsigned char i;
  if (ray_col == col && looked == look) return;
  hide_ray();
  ray_col = col;
  looked = look;
  s = BB_SCREEN + RAY_TOP * 40 + col;
  k = BB_COLOR + RAY_TOP * 40 + col;
  for (i = 0; i < RAY_ROWS; ++i) {
    under[i] = *s;
    under_ink[i] = *k;
    *s = look ? TILE_RAY : TILE_AIM;
    *k = !look ? 8 | BB_RED : (i + look) & 3 ? BB_WHITE : BB_RED;
    s += 40;
    k += 40;
  }
}

/* The giant fires in each of its ways in turn, and its guns take turns too: one that is shot off misses its. */
static void fire_giant(void) {
  static unsigned char mode = BM_FAN, gun;
  unsigned char i, shots = room_burst[LEVEL_ROOM];
  signed char spread = 1 - shots;
  int x, vx;
  if (!giant_guns || !giant_ways) return;
  do {
    mode = mode == BM_CURTAIN ? BM_FAN : mode << 1;
  } while (!(giant_ways & mode));
  for (i = 0; i < shots; ++i, spread += 2) {
    do {
      if (++gun >= giant_turrets) gun = 0;
    } while (t_kind[gun] == TK_LASER);
    if (!t_hp[gun]) continue;
    x = turret_x(gun);
    vx = (x - giant_x) / 24 + spread * 8; /* a fan */
    if (mode == BM_AIM) vx = (px[0] - x) / 50 + spread;
    if (mode == BM_SWEEP) vx = (giant_bursts_done - 2) * 20 + spread;
    if (mode == BM_CURTAIN) vx = (x - giant_x) / 10 + spread * 6;
    spawn_enemy_shot(x, giant_y - 400 + t_row[gun] * 64, vx, 55);
  }
}

/* A gun or a laser that is shot off smokes. */
static void smoke(unsigned char i) {
  flakon[0] = 1;
  flakx[0] = turret_x(i);
  flaky[0] = giant_y - 400 + t_row[i] * 64;
  flakt[0] = 12;
}

static void update_giant(void) {
  unsigned char i, ray = 0;
  if (!giant_on) return;
  if (giant_die_t) {
    hide_ray();
    if ((--giant_die_t & 15) == 15) bb_sfx(SFX_BOOM);
    if (giant_die_t) return;
    if (won) {
      game_ends(ST_WON);
      cont_t = 100; /* until fire counts */
    } else {
      start_level(level + 1);
    }
    return;
  }
  if (giant_enter_t) {
    --giant_enter_t;
    if (giant_y < 900) giant_y += 4;
    return;
  }
  for (i = 0; i < giant_turrets; ++i) {
    if (!t_hp[i]) {
      if (!flakon[0] && !(bb_rnd() & 15)) smoke(i);
    } else if (t_kind[i] == TK_LASER) {
      update_laser(i);
      if (t_lstate[i]) ray = i + 1;
    }
  }
  /* (It drifted on, and took the line eight times its width aside before it burned: to stay in it was safe.) */
  if (!ray) {
    giant_x += giant_vx;
    if (giant_x < 800 || giant_x > SKY - 800) giant_vx = -giant_vx;
  }
  if (ray--)
    show_ray((sky_to_sx(turret_x(ray)) + 12) >> 3, t_lstate[ray] == 2
                                                     ? 4 - (bb_frames >> 2 & 3)
                                                     : 0); /* it runs down */
  else
    hide_ray();

  if (giant_fire_t) {
    --giant_fire_t;
    return;
  }
  fire_giant();
  giant_fire_t = giant_burst_interval();
  if (++giant_bursts_done == 5) {
    giant_bursts_done = 0;
    giant_fire_t = 130; /* it reloads */
  }
}

static void update_world(void) {
  static unsigned char i, kind;
  int y;

  if (DUE_2(wait_t[W_COUGH])) {
    cough_dur = 125;
    wait_for(W_COUGH);
  }
  if (DUE_2(land_t)) {
    over_land = 1;
    coast_guns = 16;
    land_rows = 0;
  }
  if (bandit_rest) --bandit_rest;
  if (DUE_2(behind_ace_t)) spawn_bandit();

  if (!duel_on && !giant_on && level_kills >= LEVEL_QUOTA) {
    spawn_duel();
  }
  if (duel_on && DUE_2(duel_t)) {
    for (i = 0; i < MAX_PLANES; ++i)
      if (epflags[i] & F_DUEL) pkind[i] = PK_NONE;
    spawn_giant();
  }

  if (!duel_on && (!giant_on || level >= 5) && DUE_2(wait_t[W_ATTACK])) {
    spawn_attack(); /* later on two at once, now and then */
    if (bb_rnd() < 38 * (level > 4 ? 4 : level - 1)) spawn_attack();
    wait_for(W_ATTACK);
    if (no_room)
      wait_t[W_ATTACK] = 12; /* (on level 7 half of them stayed away) */
  }
  if (DUE_2(wait_t[W_CRATE])) {
    bring_drop(DR_CRATE);
    wait_for(W_CRATE);
  }
  if (!over_land) {
    if (DUE_2(wait_t[W_BOAT])) {
      bring_drop(DR_BOAT);
      wait_for(W_BOAT);
    }
    if (DUE_2(wait_t[W_ISLAND])) {
      spawn_island(bb_rnd() % 3, 600 + bb_rnd16() % 2800, 100);
      wait_for(W_ISLAND);
    }
    if (DUE_2(wait_t[W_RAFT])) {
      bring_drop(DR_RAFT);
      wait_for(W_RAFT);
    }
  }
  if (DUE_2(wait_t[W_BEAM])) {
    spawn_beam();
    wait_for(W_BEAM);
  }

  while (drop_cap && !drkind[drop_cap - 1]) --drop_cap;
  for (i = 0; i < drop_cap; ++i) {
    kind = drkind[i];
    if (!kind) continue;
    dry[i] += kind == DR_MEDAL ? 20 : 36; /* 8 s to fly to a medal */
    if (dry[i] > SKY + 100) {
      drkind[i] = DR_NONE;
    } else if (
      kind != DR_BOAT && !respawn_t && NEAR(dry[i], py[0], 270) &&
      NEAR(drx[i], px[0],
           270)) { /* a wing is enough, as in Blip (it took the body: 200) */
      drkind[i] = DR_NONE;
      collect_pickup(kind);
    }
  }
  while (isl_cap && !islon[isl_cap - 1]) --isl_cap;
  for (i = 0; i < isl_cap; ++i) {
    if (!islon[i]) continue;
    if (isly[i] > SKY + 200) {
      islon[i] = 0;
    } else if (DUE_2(islfire[i])) {
      if (islsize[i] != ON_LAND || isly[i] < py[0] - 500)
        try_fire_flak(islx[i], isly[i]);
      islfire[i] = islsize[i] == ON_LAND ? 170 + (bb_rnd() & 63)
                                         : 135 / ISL_GUNS[islsize[i]];
    }
  }
  for (i = 0; i < MAX_FLAK; ++i) {
    if (!flakon[i] || (flakt[i] -= 2)) continue;
    flakon[i] = 0;
    /* (within what is drawn of it: 12 pixels, not 15) */
    if (NEAR(px[0], flakx[i], 200) && NEAR(py[0], flaky[i], 200)) hit_player(0);
  }
  if (!beam_on) return;
  if (beam_delay) {
    beam_delay = beam_delay > 2 ? beam_delay - 2 : 0;
    return;
  }
  beam_y8 += 42; /* a sixth of the sky in 5 s */
  if (beam_y8 >= 32000) beam_on = 0;
  y = beam_y8 >> 3;
  if (NEAR(py[0], y, 100)) hit_player(0);
}

/* A sprite at a place in the sky. */
static void put(unsigned char slot, unsigned char image, int x, int y) {
  bb_spr(slot, image, sky_to_sx(x), sky_to_sy(y));
}

/* What flies too small for a sprite of its own each frame, both sides' shots and bursting flak, takes turns on the
 * sprites that are left: their own, and from slot on. */
static void show_shots(unsigned char slot, unsigned char last) {
  static unsigned char next, i, left, at;
  at = SLOT_SHOT;
  i = next;
  for (left = sizeof live; left && at < last; --left) {
    if (i == 0) i = sizeof live;
    if (!live[--i]) continue;
    if (i < MAX_PSHOTS) {
      put(at, SPR_SHOT, psx[i] + 128, psy[i]);
    } else if (i < MAX_PSHOTS + MAX_ESHOTS) {
      put(at, SPR_SHOT, esx[i - MAX_PSHOTS] + 128, esy[i - MAX_PSHOTS] + 170);
      bb_spr_color(at, BB_RED);
    } else {
      if (flakt[i - MAX_PSHOTS - MAX_ESHOTS] > 12) continue;
      put(at, SPR_SMOKE, flakx[i - MAX_PSHOTS - MAX_ESHOTS],
          flaky[i - MAX_PSHOTS - MAX_ESHOTS]);
    }
    at = at == SLOT_SHOT ? slot : at + 1;
  }
  next = i;
  if (at == SLOT_SHOT) {
    bb_spr_hide(at);
    at = slot;
  }
  while (at < last) bb_spr_hide(at++);
}

/* The beam right across the sky is a band of colours; it blinks until it starts to come down. */
extern unsigned char bb_split_line[]; /* the runtime's */
#define BEAM_SPLIT 2
static void show_beam(void) {
  static unsigned char shown = BEAM_SPLIT, i, y, at;
  if (!beam_on && shown == BEAM_SPLIT) return;
  y = beam_on ? sky_to_sy(beam_y8 >> 3) + 57 : 0;
  if (y > 236 || (beam_delay && bb_frames & 4)) y = 0;
  if (y) {
    at = (y - 50) >> 3;
    bb_split_mc(BEAM_SPLIT, at, BB_RED, sea_ink, BB_RED, BB_RED);
    bb_split_mc(BEAM_SPLIT + 1, at, BB_WHITE, sea_ink, BB_WHITE, BB_WHITE);
    bb_split_mc(BEAM_SPLIT + 2, at, BB_RED, sea_ink, BB_RED, BB_RED);
    bb_split_mc(BEAM_SPLIT + 3, at + 1, BB_BLUE, sea_ink, BB_BLACK,
                BB_LIGHTBLUE);
    for (i = 0; i < 4; ++i, y += 3) bb_split_line[BEAM_SPLIT + i] = y;
  }
  i = y ? BEAM_SPLIT + 4 : BEAM_SPLIT;
  if (i == shown) return;
  shown = i;
  bb_splits_on(i);
}

static unsigned char shots_next;

/* The ships move each frame; the rest and the shots take a frame each. */
static void render_sprites(void) {
  static unsigned char i, slot, last, next, next_drop, left;
  static signed char turn;
  static int x, y;
  if (!respawn_t &&
      (!hurt_t ||
       bb_frames & 2)) /* near a stall it shakes, and then it smokes */
    put(SLOT_P1, stalling && bb_frames & 4 ? SPR_SMOKE : ship_image(0),
        stall_hold > 15 ? px[0] + (bb_frames & 2 ? 16 : -16) : px[0], py[0]);
  else
    bb_spr_hide(SLOT_P1);
  if (wingman_flies() && (!w_hurt_t || bb_frames & 2)) {
    put(SLOT_P2, ship_image(1), px[1], py[1]);
    bb_spr_color(SLOT_P2, BB_CYAN);
  } else
    bb_spr_hide(SLOT_P2);
  if (shots_next ^= 1) {
    show_shots(slot, last);
    return;
  }

  slot = SLOT_FOE;
  last = 8;
  if (giant_on) {
    last = SLOT_GIANT;
    x = sky_to_sx(giant_x) - 36;
    y = sky_to_sy(giant_y) - 16;
    bb_spr(SLOT_GIANT, SPR_GIANT_LEFT, x, y);
    bb_spr(SLOT_GIANT + 1, SPR_GIANT_RIGHT, x + 48, y);
    if (giant_die_t) { /* it burns all over, and then it is gone */
      if (giant_die_t < 40) {
        bb_spr_hide(SLOT_GIANT);
        bb_spr_hide(SLOT_GIANT + 1);
      } else if (giant_die_t & 4) {
        bb_spr_color(SLOT_GIANT, BB_WHITE);
        bb_spr_color(SLOT_GIANT + 1, BB_WHITE);
      }
      for (; slot < last && giant_die_t > 15; ++slot) {
        bb_spr(slot, SPR_SMOKE, x + 6 + (bb_rnd() & 63),
               y - 8 + (bb_rnd() & 31));
        bb_spr_color(slot, slot & 1 ? BB_YELLOW : BB_RED);
      }
    }
  }
  if (behind_ace_t && bb_frames & 8) /* where the bandit will come up */
    bb_spr(slot++, SPR_ARROW, sky_to_sx(bandit_x), 160);
  if (beam_on) /* its motor */
    put(slot++, SPR_MOTOR, beam_mx, beam_y8 >> 3);
  /* Two of the drops, in turn where there are more. */
  for (i = MAX_DROPS, left = 2; i && left && slot < last; --i) {
    next_drop = (next_drop + 1) & (MAX_DROPS - 1);
    if (!drkind[next_drop]) continue;
    put(slot, drkind[next_drop] == DR_MEDAL ? SPR_MEDAL : SPR_CRATE,
        drx[next_drop], dry[next_drop]);
    if (drkind[next_drop] == DR_GUN)
      bb_spr_color(slot, BB_CYAN);
    else if (drkind[next_drop] == DR_CRATE)
      bb_spr_color(slot, BB_LIGHTGREEN);
    ++slot;
    --left;
  }
  /* The planes: where there are too many, they take turns. */
  for (left = plane_cap; left && slot < last; --left) {
    if (++next >= plane_cap) next = 0;
    if (!pkind[next]) continue;
    x = epx[next];
    y = epy[next];
    if ((unsigned int)(x + 800) > SKY + 1200 || y < -100 || y > 3754) continue;
    /* in a tight turn a plane is banked over, its wings seen from the side */
    turn = epturn[next];
    bb_spr(slot,
           (turn > 27 || turn < -27 ? SPR_FOE_BANK_0 : SPR_FOE_0) +
             ((unsigned char)((ephead[next] >> 8) + 8) >> 4),
           (x >> 4) + 35, sky_to_sy(y));
    bb_spr_color(slot, epflags[next] & F_BURNS ? next & 1 ? BB_YELLOW : BB_RED
                       : pkind[next] == PK_ACE ? BB_YELLOW
                       : pkind[next] == PK_RAIDER ? BB_ORANGE
                                                  : BB_GREEN);
    ++slot;
  }
}

/* The top bar's free place: what is about to happen, blinking, or else the wingman's health. */
static void show_alert(void) {
  static unsigned char shown_health;
  const char *t = 0;
  if (state == ST_PLAY) {
    if (stalling || stall_hold > 15)
      t = " STALL! ";
    else if (beam_on && beam_delay)
      t = " LASER! ";
    else if (giant_on && giant_enter_t)
      t = bb_frames & 32 ? "WARNING!" : giant_name;
    else if (giant_die_t)
      t = " CLEAR! ";
    else if (duel_on && duel_t > 1100)
      t = "AN ACE! ";
    else if (call_t)
      t = called;
    else if (ammo <= 50)
      t = ammo ? "LOW AMMO" : "NO AMMO ";
  }
  if (call_t) --call_t;
  if (!t) {
    t = "P2 ";
    if (!two_player || !w_lives)
      t = "        ";
    else if (w_form_t > 50 && bb_frames & 128) /* in turn with P2's health */
      t = w_form_t >= 500 ? "SLOT  X3" : "SLOT  X2";
  } else if (bb_frames & 8) {
    t = "        ";
  }
  if (t == said && shown_health == w_health) return;
  said = t;
  shown_health = w_health;
  bb_text(26, 0, t, BB_YELLOW);
  if (two_player && t[2] == ' ' && t[0] != ' ')
    bb_hearts(29, w_health, 5, 5, BB_CYAN);
}

/* ---- title & main loop ---- */

static void title(void) {
  state = ST_TITLE;
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLUE, BB_BLACK, BB_LIGHTBLUE);
  bb_spr_all_hide();
  size_giant(0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_ANTHEM);
  if (best) {
    bb_text(14, 1, "BEST", BB_YELLOW);
    bb_num(19, 1, (unsigned int)(best / 10), 5, BB_WHITE);
  }
  bb_text(6, 13, BB_JOIN_TEXT, BB_CYAN);
  two_player = 0; /* (one may have joined the last game) */
  for (;;) {
    bb_frame();
    bb_ai_choice(17);
    bb_press_fire(19, BB_WHITE);
    bb_spr(SLOT_P1, SPR_FIGHTER, 236, 76);
    if (bb_btnp(BB_FIRE)) break;
  }
  bb_player_one();
}

/* A game, or the rest of one that is continued. */
static void enlist(void) {
  score = 0;
  lives = 3;
  guns = 1;
  streak = 0;
  refit();
}

static void beside_gauges(unsigned char *map) {
  static unsigned char *m;
  m = map + 22 * 40;
  memcpy(m + 80, m + 40, 28);
  memcpy(m + 40, m, 28);
  m[118] = m[78];
  m[119] = m[79];
  m[78] = m[38];
  m[79] = m[39];
}

/* The sea moves a quarter a frame. */
static void move_sea(void) {
  unsigned char i;
  --scroll_t;
  if (scroll_t <= 4 && !top_made) make_top_row();
  if (scroll_t) return;
  hide_ray();
  /* The gauges stay: only what is beside them moves. */
  beside_gauges(BB_SCREEN);
  if (inked) {
    --inked;
    beside_gauges(BB_COLOR);
    bb_scroll_down(1, 22);
  } else { /* the colours are all the same: half the work */
    memmove(BB_SCREEN + 2 * 40, BB_SCREEN + 40, 21 * 40);
  }
  memcpy(BB_SCREEN + 40, top_tiles, 40);
  memcpy(BB_COLOR + 40, top_inks, 40);
  top_made = 0;
  for (i = 0; i < isl_cap; ++i) isly[i] += 170; /* with the sea */
  /* as fast as the boats and the drops: 18 a frame at cruise */
  scroll_t = airspeed >= 1200 ? 8 : airspeed <= 800 ? 13 : 9;
  if (state == ST_TAKEOFF && takeoff_t < 240) /* it rolls off slowly */
    scroll_t = 24 - (unsigned char)takeoff_t / 16;
}

static void fly(void) {
  static unsigned char turn;
  if (hurt_t == 47) sea(BB_BLACK);
  if (hurt_t) --hurt_t;
  if (due(&respawn_t)) {
    refit();
    hurt_t = 75;
    sea(BB_BLACK);
    hud();
  }
  move_sea();
  if (state == ST_TAKEOFF) {
    read_stick();
    takeoff_t += joy & BB_FIRE ? 5 : 2;
    if (takeoff_t >= 1100) {
      state = ST_PLAY;
      spawn_opening();
    }
  } else {
    update_controls();
    update_giant();
    if (turn ^= 1) { /* these go every second frame, by two frames */
      update_pshots();
      update_eshots();
    } else {
      update_planes();
      update_world();
    }
  }
}

static void offer_continue(void) {
  bb_text(14, 11, "CONTINUE?", BB_WHITE);
  bb_num(24, 11, (cont_t + 49) / 50, 1, BB_YELLOW);
  bb_best(15, 13, score / 10, best_was / 10);
  /* a press counts after 0.8 s: not one still meant for a shot */
  if (cont_t < 410 && bb_btnp(BB_FIRE)) {
    memcpy(BB_SCREEN + END_ROWS, under_words, 120);
    memcpy(BB_COLOR + END_ROWS, under_inks, 120);
    enlist();
    hurt_t = 75;
    state = ST_PLAY;
    hud();
  } else if (due(&cont_t)) {
    state = ST_TITLE;
  }
}

int main(void) {
  bb_init();
  for (;;) {
    title();
    won = invuln_cheat = 0;
    enlist();
    start_level(1);
    while (state != ST_TITLE) {
      bb_frame();
      if (state == ST_WON) {
        bb_text(15, 11, "YOU  WON!!", BB_YELLOW);
        bb_text(10, 12, "ALL 7 WAVES CLEARED", BB_WHITE);
        bb_best(15, 13, score / 10, best_was / 10);
        if (cont_t)
          --cont_t;
        else if (bb_btnp(BB_FIRE))
          state = ST_TITLE;
      } else if (state == ST_CONTINUE) {
        offer_continue();
      } else {
        do fly();
        while (state < ST_CONTINUE && bb_again());
        if (state < ST_CONTINUE) render_sprites();
        show_beam();
        show_alert();
      }
      if (hud_due) draw_hud();
    }
  }
}
