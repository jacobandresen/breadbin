/* Brawler - one-on-one martial arts fighter (1P ladder, 2P versus, training).
 * Implements blip-spec's brawler.spec. Made with Breadbin Studio.
 *
 *   back        high guard         down+back   low guard
 *   fire        punch              down+fire   low kick / sweep
 *   up+fire     high kick / punch  motions     three fighter tricks!
 *   2P versus:  port 2 = P1, port 1 = P2 */

#ifdef __CC65__
#pragma codesize(100) /* small rather than fast: 1 KB of the 46 */
#endif
#include <string.h>
#include "bb.h"
#include "bbgame.h"
#include "assets.h"

/* The fighters: three bodies in 11 poses, in SPRITES: "gi stand" to "suit jump", in this order. They are loaded
 * while playing: bb_spr_load() puts the pose a fighter takes into its four images, the two halves of the black
 * outline, then of the colours under it. */
enum {
  POSE_STAND,
  POSE_WALK,
  POSE_CROUCH,
  POSE_GUARD,
  POSE_HURT,
  POSE_DOWN,
  POSE_PUNCH,
  POSE_KICK,
  POSE_UPPER,
  POSE_SWEEP,
  POSE_JUMP,
  POSES
};
enum { BODY_GI, BODY_BARE, BODY_SUIT, BODIES };

/* How far the halves of each picture are from the middle of its fighter, upper and lower: an arm or a leg needs the
 * room. */
static const signed char pose_dx[BODIES][POSES * 2] = {
  {8, 2, 8, 4, -2, 2, -2, -2, -2, -4, -12, 0, 14, 2, 2, 16, 10, 4, 24, 0, 2, 4},
  {10, 2, 12, 2, 6, 2, 10, -4, 4, -2, -10, 0, 20, 2, 6, 12, 10, 4, 20, 0, 8, 0},
  {4, 0, 2, 4, -2, 2, 0, 0, -12, -4, -12, 0, 22, 4, 0, 20, 10, 4, 22, 0, 4, 4},
};

/* The C64's joystick has one button; the rule tests press the kick too. */
#define BTN_PUNCH BB_FIRE
#define BTN_KICK  0x20
#define BTN_BOTH  (BTN_PUNCH | BTN_KICK)

/* Positions are in 1/16 pixel, times in frames (50 a second). */
#define FLOOR_Y     126 /* a standing fighter's y in pixels */
#define FLOOR_SUB   (FLOOR_Y * 16)
#define STAGE_LEFT  (16 * 16)
#define STAGE_RIGHT (256 * 16)
#define STAGE_W     (STAGE_RIGHT - STAGE_LEFT)

#define ROSTER      14
#define LADDER_LEN  13
#define ROUND_TIME  (45 * 50)
#define BOW_TIME    105
#define FRUIT_AT    (33 * 50) /* (left of the round) */
#define FRUIT_LIFE  (9 * 50)
#define FRUIT_X     (STAGE_LEFT + STAGE_W / 2)
#define BONUS_TIME  (20 * 50)
#define CONT_TIME   (9 * 50)
#define MAX_BARRELS 10

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned char gravity = 4;
unsigned char throw_reach = 6; /* pixels further than two bodies can get */

/* Fighter IDs */
enum {
  F_RYUKA,
  F_BRUTUS,
  F_KESTREL,
  F_GIOTTO,
  F_WEBBER,
  F_GAMMA,
  F_ZENITH,
  F_JADE,
  F_REGENT,
  F_KITE,
  F_AURELIA,
  F_MACK,
  F_DRAKE,
  F_LANCER
};

/* Trick kinds */
enum {
  TRK_NONE,
  TRK_BOLT,
  TRK_RISE,
  TRK_COUNTER,
  TRK_CHARGE,
  TRK_GRAB,
  TRK_QUAKE,
  TRK_LEAP,
  TRK_FLURRY,
  TRK_SLIDE,
  TRK_STEP,
  TRK_BROTHERS,
  TRK_LASER,
  TRK_DRIVEBY,
  TRK_NUNCHAKU,
  TRK_ONEINCH,
  TRICKS
};

enum { MODE_LADDER, MODE_VS, MODE_TRAIN, MODE_SURVIVE, MODES };

enum {
  GS_TITLE,
  GS_SELECT,
  GS_BOW,
  GS_FIGHT,
  GS_ROUND_END,
  GS_BONUS,
  GS_CONTINUE,
  GS_GAMEOVER,
  GS_CHAMPION,
  GS_CHALLENGER
};

/* Fighter states */
enum {
  ST_IDLE,
  ST_GUARD,
  ST_LGUARD,
  ST_CROUCH,
  ST_ATK,
  ST_HURT,
  ST_DOWN,
  ST_DIZZY,
  ST_STUN,
  ST_COUNTER
};

/* Attack kinds */
enum {
  ATK_NONE,
  ATK_LPUNCH,
  ATK_LKICK,
  ATK_HPUNCH,
  ATK_HKICK,
  ATK_SWEEP,
  ATK_UPPER,
  ATK_THROW,
  ATK_JPUNCH,
  ATK_JKICK,
  ATK_FLYKICK,
  ATK_HOOK,
  ATK_ROUNDHOUSE,
  ATK_SPINKICK,
  ATK_TRICK1,
  ATK_TRICK2,
  ATK_TRICK3,
  ATTACKS
};

/* How long each leaves the other reeling: the harder, the longer. (At 14 for all, half of a masher's quick punches landed
 * on somebody still reeling from the last.) */
static const unsigned char atk_stun[ATTACKS] = {
  14, 10, 12, 13, 18, 14, 14, 14, 13, 14, 16, 15, 15, 14, 17, 17, 17};

/* What a blow is like */
#define HIT_LOW   1
#define HIT_KNOCK 2 /* floors */
#define HIT_SURE  4 /* cannot be blocked */
#define HIT_HEAVY 8
#define HIT_LONG  16 /* reaches further */
#define HIT_LASER 32
#define HIT_TRICK 64
#define HIT_WEAK  128

/* The attacks: frames until they hit, frames open after that, damage and kind (the tricks' last two come below) */
static const unsigned char atk_startup[ATTACKS] = {6, 4,  5, 9, 12, 8, 7, 4, 4,
                                                   5, 12, 7, 7, 9,  6, 6, 6};
static const unsigned char atk_recovery[ATTACKS] = {
  12, 6, 6, 11, 16, 12, 14, 12, 6, 6, 10, 10, 10, 12, 12, 12, 12};
static const unsigned char atk_dmg[ATTACKS] = {0,  5, 7,  9,  17, 13, 15,
                                               18, 9, 13, 15, 12, 12, 16};
static const unsigned char atk_kind[ATTACKS] = {0,
                                                HIT_LOW,
                                                HIT_LOW,
                                                HIT_HEAVY,
                                                HIT_HEAVY,
                                                HIT_LOW | HIT_KNOCK | HIT_HEAVY,
                                                HIT_KNOCK | HIT_HEAVY,
                                                HIT_KNOCK | HIT_SURE,
                                                0,
                                                0,
                                                HIT_HEAVY | HIT_LONG,
                                                0,
                                                0,
                                                HIT_HEAVY,
                                                HIT_TRICK,
                                                HIT_TRICK,
                                                HIT_TRICK};

/* The tricks: damage, how long they take, and kind */
static const unsigned char trk_dmg[TRICKS] = {0, 16, 17, 16, 16,  18, 15, 15,
                                              3, 14, 0,  10, 120, 16, 16, 18};
static const unsigned char trk_time[TRICKS] = {0,  20, 22, 30, 20, 20, 22, 20,
                                               30, 20, 12, 16, 22, 20, 20, 20};
static const unsigned char trk_kind[TRICKS] = {0,
                                               0,
                                               HIT_KNOCK,
                                               0,
                                               HIT_KNOCK | HIT_LONG,
                                               HIT_KNOCK | HIT_SURE | HIT_LONG,
                                               HIT_LOW | HIT_KNOCK | HIT_HEAVY,
                                               HIT_KNOCK | HIT_LONG,
                                               0,
                                               HIT_LOW | HIT_KNOCK | HIT_LONG,
                                               0,
                                               HIT_LOW,
                                               HIT_KNOCK | HIT_HEAVY |
                                                 HIT_LASER,
                                               0,
                                               0,
                                               HIT_KNOCK};

/* A run of three buttons, 2 bits each */
#define CB_P            1
#define CB_K            2
#define COMBO3(a, b, c) ((a) | (b) << 2 | (c) << 4)

typedef struct {
  char name[7];
  unsigned char body, col, hp;
  unsigned char walk_spd, jump_v0; /* per frame */
  unsigned int str_pct;
  unsigned char reach_pct, size_pct;
  unsigned char stage;
  unsigned char trick[3];
  unsigned char combo; /* 0 = none */
} FighterDef;

/* clang-format off */
static const FighterDef roster[ROSTER] = {
  {"RYUKA ", BODY_GI, BB_WHITE, 100, 17, 80, 100, 100, 100, ROOM_THE_ISLAND, {TRK_BOLT, TRK_RISE, TRK_COUNTER}, COMBO3(CB_P, CB_P, CB_K)},
  {"BRUTUS", BODY_BARE, BB_PURPLE, 120, 13, 70, 128, 88, 100, ROOM_THE_DOCKS, {TRK_CHARGE, TRK_GRAB, TRK_QUAKE}, COMBO3(CB_K, CB_P, CB_P)},
  {"KESTRL", BODY_SUIT, BB_CYAN, 108, 23, 89, 96, 112, 100, ROOM_AIR_BASE, {TRK_LEAP, TRK_FLURRY, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
  {"GIOTTO", BODY_SUIT, BB_GREEN, 96, 31, 104, 120, 56, 50, ROOM_BATH_HOUSE, {TRK_BOLT, TRK_BROTHERS, TRK_SLIDE}, COMBO3(CB_P, CB_K, CB_K)},
  {"WEBBER", BODY_SUIT, BB_LIGHTBLUE, 90, 43, 96, 92, 108, 100, ROOM_ROOFTOP, {TRK_BOLT, TRK_FLURRY, TRK_STEP}, COMBO3(CB_K, CB_P, CB_K)},
  {"GAMMA ", BODY_BARE, BB_GREEN, 92, 12, 72, 145, 123, 150, ROOM_RIVER_VLG, {TRK_CHARGE, TRK_GRAB, TRK_QUAKE}, COMBO3(CB_P, CB_P, CB_P)},
  {"ZENITH", BODY_SUIT, BB_PURPLE, 200, 45, 80, 300, 100, 100, ROOM_FORTRESS, {TRK_LASER, TRK_QUAKE, TRK_STEP}, 0},
  {"JADE  ", BODY_GI, BB_GREEN, 96, 25, 94, 94, 114, 100, ROOM_TEMPLE, {TRK_LEAP, TRK_COUNTER, TRK_FLURRY}, COMBO3(CB_K, CB_P, CB_K)},
  {"REGENT", BODY_SUIT, BB_YELLOW, 106, 16, 77, 106, 102, 100, ROOM_AIR_BASE, {TRK_CHARGE, TRK_GRAB, TRK_STEP}, COMBO3(CB_P, CB_P, CB_K)},
  {"KITE  ", BODY_SUIT, BB_CYAN, 98, 28, 93, 98, 112, 100, ROOM_AIR_BASE, {TRK_LEAP, TRK_COUNTER, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_P)},
  {"AURELA", BODY_SUIT, BB_ORANGE, 106, 12, 69, 108, 102, 108, ROOM_THE_DOCKS, {TRK_CHARGE, TRK_COUNTER, TRK_QUAKE}, COMBO3(CB_P, CB_K, CB_P)},
  {"MACK  ", BODY_GI, BB_PINK, 108, 20, 82, 105, 100, 100, ROOM_THE_STREET, {TRK_DRIVEBY, TRK_RISE, TRK_FLURRY}, COMBO3(CB_P, CB_P, CB_P)},
  {"DRAKE ", BODY_SUIT, BB_YELLOW, 110, 27, 91, 108, 106, 100, ROOM_PAGODA, {TRK_NUNCHAKU, TRK_ONEINCH, TRK_LEAP}, COMBO3(CB_P, CB_K, CB_K)},
  {"LANCER", BODY_GI, BB_CYAN, 112, 21, 87, 110, 108, 102, ROOM_COLOSSEUM, {TRK_LEAP, TRK_GRAB, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
};
/* clang-format on */

/* The stages are the rooms after the arena. A fight is in the arena, with what is
 * painted in rows 4 to 11 of the stage's room before its sky (the docks have
 * nothing painted there, and keep the arena's harbour); the hills are in the
 * room's own colour. Above it in the room is its name. Its other values: the sky's three colours
 * from the top down, the ground behind the fighters' feet, what the people stand
 * before (blue: water), what is behind the gauges, the ground in front, and the
 * tune. For a stage more, add a room and name it in the roster. */

/* Base ladder order (Brutus first, Gamma 12th, Zenith 13th) */
static const unsigned char base_order[ROSTER] = {
  F_BRUTUS, F_KESTREL, F_GIOTTO, F_REGENT, F_WEBBER, F_AURELIA, F_JADE,
  F_KITE,   F_MACK,    F_DRAKE,  F_LANCER, F_RYUKA,  F_GAMMA,   F_ZENITH};

static unsigned char mode, gstate;
static unsigned int gtimer; /* until the state ends */
static unsigned char bout;
static unsigned char ladder[LADDER_LEN];
static unsigned char rounds_won, rounds_lost;
static unsigned int round_timer; /* frames left */
static unsigned char first_blow; /* has landed */
static unsigned char shout_t;    /* a shout is up so long yet */
static unsigned int points;      /* player 1's, in tens */
static unsigned char continue_ease;
static unsigned char beaten; /* in survival */
static unsigned char shadow; /* the last fight of all: 1 now, 2 it is over */
static unsigned char
  train_done; /* lessons: a bit for each trick and one for the combo */
static unsigned int train_end_t;
static unsigned char p_confirm[2];

/* The fighters: player 1, then player 2 or the computer */
static int fx[2], fy[2], fvx[2], fvy[2];
static unsigned char gap; /* between the two, in pixels */
static unsigned char fid[2];
static unsigned char fhp[2];
static unsigned char facing[2];         /* 1 = left */
static unsigned char fst[2], ftimer[2]; /* ST_, and until it ends */
static unsigned char fatk[2], fatk_kind[2],
  fatk_age[2]; /* ATK_, its TRK_, and frames since it began */
static unsigned char fatk_weak[2]; /* a tired trick */
static unsigned char fatk_fin[2];  /* it ends the fighter's own combo */
static unsigned char fbase_dmg[2];
static unsigned char fhit[2],
  fhit_clean[2]; /* it has struck; and was not blocked */
static unsigned char fflurry_n[2];
static unsigned char air_jkick[2]; /* kicked in this jump */
static unsigned char blows_landed[2], last_trick[2];
static unsigned char buf_atk[2]; /* the next attack, asked for early */
static unsigned char run_len[2], run_seq[2];
static unsigned char combo_hits[2]; /* taken in a row */
static unsigned int recent_dmg[2];
static unsigned char recent_dec[2], been_dizzy[2];
static unsigned char web_hits[2];

/* Fighting well fills the spirit gauge up to 100, which pays for a super: the first trick at twice its strength. It is
 * kept from round to round. */
#define SPIRIT_FULL 100
static unsigned char spirit[2], last_blow[2]; /* the last to land, an ATK_ */
static unsigned char fsuper[2];
static unsigned char lofted[2]; /* sent up, open to one more on the way down */

/* What runs out by itself */
static unsigned char timers[16];
#define buf_t     timers
#define run_t     (timers + 2)
#define stagger_t (timers + 4)
#define invuln_t  (timers + 6)
#define throw_cd  (timers + 8)
#define parry_t   (timers + 10)
#define trick_cd  (timers + 12)
#define web_t     (timers + 14)

/* The stick's last 16 frames: down 1, forward 2, back 4 */
static unsigned char pushes[2], push_held[2], push_age[2];

/* Bolts */
static int fbx[2], fbvx[2];
static unsigned char fbon[2], fb_web[2], fb_weak[2], fb_super[2];
static unsigned char bolt_hits; /* now: that is never a counter-hit */

/* Giotto's brothers: called, still to come, frames until the next, running now, and how many have come */
static unsigned char bro_used[2], bro_left[2], bro_wait[2], bro_on[2],
  bro_came[2];
static int bro_x[2], bro_vx[2];

static unsigned char fruit_spawned, fruit_on;
static unsigned int fruit_t;

/* The bonus round's barrels: 5 standing or 10 falling; or the 3 parts of a car */
#define CAR 3
static unsigned char bonus_n, barrels_left, barrels_broken;
static unsigned char bar_st[MAX_BARRELS]; /* 1 = there, 2 = still to fall */
static unsigned char bar_hp[MAX_BARRELS];
static int bar_x[MAX_BARRELS], bar_y[MAX_BARRELS], bar_vy[MAX_BARRELS];
static unsigned char bar_drop_t;

static unsigned char ai_timer, ai_joy, ai_press;
/* How often you began each blow (ATK_) lately; and how well the opponent, from the third fight on, knew the last one
 * before it came: up to 248, for one that comes every time */
static unsigned char habits[ATK_TRICK3 + 1], expected;

static unsigned char spark_t, flash_t;
static int spark_x, spark_y;

/* Bolts, stars, barrels: asked for while the game moves on, and drawn with the fighters. */
static unsigned char effects, effect_img[4], effect_ink[4];
static int effect_x[4], effect_y[4]; /* their middles */

static void effect(unsigned char img, int x, int y, unsigned char ink) {
  if (effects == 4) return;
  effect_img[effects] = img;
  effect_x[effects] = x;
  effect_y[effects] = y;
  effect_ink[effects++] = ink;
}

/* ── Helpers ── */

#define FWD(p)  (facing[p] ? BB_LEFT : BB_RIGHT)
#define BACK(p) (facing[p] ? BB_RIGHT : BB_LEFT)
/* So far the way p faces */
static int __fastcall__ ahead(unsigned char p, int by) {
  return facing[p] ? -by : by;
}

static void keep_on_stage(unsigned char who) {
  unsigned char p = who;
  if (fx[p] < STAGE_LEFT) fx[p] = STAGE_LEFT;
  if (fx[p] > STAGE_RIGHT) fx[p] = STAGE_RIGHT;
}

/* How near two bodies get: two of 100 stand 34 pixels apart, two fifths of a height. (At 14 they were one blob.) */
static unsigned char nearest(void) {
  return (roster[fid[0]].size_pct + roster[fid[1]].size_pct) * 11 >> 6;
}

/* Nobody goes through the other, but only over: with neither a quarter of a height above the other, they push each other
 * out. (Solid only on the floor, a flying kick went through the body and out behind its guard.) */
static void keep_apart(void) {
  static int off, in;
  if (bb_abs(fy[0] - fy[1]) > 340) return;
  off = fx[1] - fx[0];
  in = nearest() * 16 - bb_abs(off);
  if (in <= 0) return;
  in = in > 128 ? 64 : in >> 1;
  if (off < 0) in = -in;
  fx[0] -= in;
  fx[1] += in;
  keep_on_stage(0);
  keep_on_stage(1);
}

static unsigned char reach_of(unsigned char p) { /* 58 pixels for Ryuka */
  return 37 * roster[fid[p]].reach_pct >> 6;
}

static unsigned char kind_of(unsigned char p) {
  return atk_kind[fatk[p]] | trk_kind[fatk_kind[p]] |
         (fatk_weak[p] ? HIT_WEAK : 0) |
         (fatk_fin[p] || fid[p] == F_ZENITH ? HIT_KNOCK : 0);
}

/* ── Words ── */

/* The fixed lines of text: where they stand, their colour, and what they say. (A table, because a call of bb_text with
 * constants takes twice the memory.) */
enum {
  W_CHALLENGER,
  W_FIGHT,
  W_GAME_OVER,
  W_PRESS_FIRE,
  W_CHOOSE,
  W_CONTINUE,
  W_NO_KO,
  W_FINAL,
  W_ROUND,
  W_OF_13,
  W_BONUS,
  W_DRAW,
  W_PERFECT,
  W_GREAT,
  W_TIME,
  W_VITAL,
  W_KO,
  W_TIME_UP,
  W_CHAMPION,
  W_PURE,
  W_SINCE,
  W_SHADOW
};
static const struct {
  unsigned char x, y, ink;
  const char *text;
} words[] = {{12, 8, BB_YELLOW, "NEW CHALLENGER!"},
             {17, 12, BB_WHITE, "FIGHT!"},
             {12, 8, BB_YELLOW, "   GAME OVER   "},
             {14, 10, BB_WHITE, "PRESS  FIRE"},
             {13, 15, BB_YELLOW, "CHOOSE FIGHTER"},
             {12, 8, BB_YELLOW, "CONTINUE? FIRE!"},
             {16, 10, BB_WHITE, "       "},
             {14, 10, BB_YELLOW, "FINAL ROUND"},
             {16, 10, BB_YELLOW, "ROUND"},
             {13, 8, BB_WHITE, "FIGHT    OF 13"},
             {17, 3, BB_YELLOW, "BONUS!"},
             {18, 6, BB_WHITE, "DRAW"},
             {16, 6, BB_YELLOW, "PERFECT"},
             {17, 6, BB_YELLOW, "GREAT"},
             {14, 7, BB_WHITE, "TIME"},
             {14, 8, BB_WHITE, "VITAL"},
             {18, 10, BB_YELLOW, "K.O."},
             {16, 10, BB_YELLOW, "TIME UP"},
             {15, 6, BB_YELLOW, "CHAMPION"},
             {5, 8, BB_WHITE, "THE WHOLE LADDER, NO CONTINUE"},
             {5, 8, BB_WHITE, "SCORE SINCE THE LAST CONTINUE"},
             {14, 8, BB_YELLOW, "YOUR SHADOW"}};

static void say(unsigned char w) {
  bb_text(words[w].x, words[w].y, words[w].text, words[w].ink);
}

static unsigned char waited(void) {
  if (gtimer) --gtimer;
  return gtimer == 0;
}

static unsigned char rival(void) { /* in training and on the title */
  return fid[0] == F_BRUTUS ? F_RYUKA : F_BRUTUS;
}

static unsigned char beside(unsigned char id, unsigned char by) {
  return (id + by) % ROSTER;
}

/* The level of AI changes the climb, not the first fight: that one stays easy. */
static unsigned char ai_think_frames(unsigned char fight) {
  return 26 - fight * bb_by_ai(8, 11, 14) / 12 + continue_ease * 2;
}

/* How sharp the opponent is, in a hundredth: from -45 in the first fight to 80 in the last (45 CHILL, 110 WICKED). Below zero it stands and
 * hesitates that often. */
static signed char ai_sharp(void) {
  return bout * bb_by_ai(90, 125, 155) / 12 - 45 - continue_ease * 12;
}

/* How often it guards a blow, in a hundred: quick ones much less than those that hurt, and more the better it knows the
 * blow. */
static unsigned char ai_guard_pct(unsigned char hurts) {
  signed char sharp = ai_sharp();
  return (hurts ? 55 + sharp * 2 / 5 : 22 + sharp / 5) + (expected >> 2);
}

/* The stage of fight i */
static unsigned char home(unsigned char i) {
  return roster[ladder[i]].stage;
}

static void build_ladder(unsigned char player_id) {
  unsigned char i, k, n = 0, tmp;
  for (i = 0; i < ROSTER; ++i) {
    if (base_order[i] != player_id) ladder[n++] = base_order[i];
  }
  /* Ensure no two consecutive fights share the same home stage */
  for (i = 1; i < LADDER_LEN; ++i) {
    if (home(i) != home(i - 1)) continue;
    for (k = 0; k < LADDER_LEN - 2; ++k) { /* one to change places with */
      if (k == i || k == i - 1 || home(k) == home(i - 1) ||
          (i + 1 < LADDER_LEN && home(k) == home(i + 1)) ||
          (k && home(i) == home(k - 1)) || home(i) == home(k + 1))
        continue;
      tmp = ladder[i];
      ladder[i] = ladder[k];
      ladder[k] = tmp;
      break;
    }
  }
}

/* ── The screen ── */

static void draw_bar(unsigned char x, unsigned char p) {
  unsigned char i, full = fhp[p] * 14u / roster[fid[p]].hp;
  if (fhp[p] && full == 0) full = 1;
  for (i = 0; i < 14; ++i) { /* both empty towards the clock */
    if ((p ? 13 - i : i) < full)
      bb_set_tile_col(x + i, 1, TILE_HP, BB_YELLOW);
    else
      bb_set_tile_col(x + i, 1, TILE_HP_EMPTY, BB_RED);
  }
}

static void draw_digit(unsigned char x, unsigned char d) {
  bb_set_tile_col(x, 0, TILE_DIGIT + d * 2, BB_WHITE | 8);
  bb_set_tile_col(x, 1, TILE_DIGIT + 1 + d * 2, BB_WHITE | 8);
}

static void draw_won(unsigned char x, unsigned char won) {
  bb_set_tile_col(x, 2, won ? TILE_WON : TILE_TO_WIN,
                  won ? BB_YELLOW : BB_BLACK);
}

static void draw_spirit(unsigned char p) {
  unsigned char at, x = p ? 30 : 9, on = p ? -1 : 1, has = spirit[p];
  if (has == SPIRIT_FULL) {
    bb_text(p ? 25 : 9, 2, "SUPER!", BB_YELLOW);
    return;
  }
  for (at = 17; at <= 6 * 17; at += 17, x += on) /* towards the clock */
    if (has >= at)
      bb_set_tile_col(x, 2, TILE_HP, BB_CYAN);
    else
      bb_set_tile_col(x, 2, TILE_HP_EMPTY, BB_BLACK);
}

/* The first opponents up the ladder have no spirit, and neither has the boss, whose first trick is the laser. */
static void gain_spirit(unsigned char who, unsigned char by) {
  unsigned char p = who;
  if (spirit[p] == SPIRIT_FULL || fsuper[p] || fid[p] == F_ZENITH ||
      (p && mode != MODE_VS && bout < 5))
    return;
  spirit[p] += by;
  if (spirit[p] >= SPIRIT_FULL) {
    spirit[p] = SPIRIT_FULL;
    bb_sfx(SFX_SPEC);
  }
  draw_spirit(p);
}

static void draw_hud(void) {
  unsigned char i, secs = round_timer / 50;
  draw_bar(3, 0);
  if (gstate != GS_BONUS) draw_bar(23, 1);
  draw_digit(19, secs / 10);
  draw_digit(20, secs % 10);
  for (i = 0; i < 2; ++i) { /* the sides of its plate */
    bb_set_tile_col(18, i, TILE_CLOCK_LEFT, BB_WHITE | 8);
    bb_set_tile_col(21, i, TILE_CLOCK_RIGHT, BB_WHITE | 8);
  }
  bb_score(5, 3, points, 1, BB_WHITE);
  for (i = 0; i < 2; ++i) {
    draw_won(16 - i, i < rounds_won);
    draw_won(23 + i, i < rounds_lost);
  }
}

/* A fighter's face (in TILES, 2 by 2, after the 256: eight to a row, in the roster's order) at x, 0 and its name; the right one looks left, so its pixels go the other way round. */
static void draw_face(unsigned char p, unsigned char x) {
  unsigned char i, k, b,
    tile = TILE_FACE + p * 4,
    face = MORE_FACE_RYUKA + (fid[p] & 8) * 4 + (fid[p] & 7) * 2;
  const unsigned char *from;
  unsigned char *to = (unsigned char *)bb_tile_picture(tile);
  for (i = 0; i < 4; ++i) {
    from = bb_more_tiles[face + (i >> 1) * 16 + ((i & 1) ^ p)];
    for (k = 0; k < 8; ++k) {
      b = from[k];
      *to++ = p ? b << 6 | b >> 6 | (b & 12) << 2 | (b & 48) >> 2 : b;
    }
    bb_set_tile_col(x + (i & 1), i >> 1, tile + i, bb_more_color[face]);
  }
  bb_text(p ? 31 : 3, 2, roster[fid[p]].name, BB_WHITE);
}

static void set_sky(unsigned char stg, unsigned char border) {
  /* From which row on: the background and the people's or the ground's second colour; from SKY on, the stage's */
  enum { SKY = 16 };
  static const unsigned char bands[10][3] = {
    {0, SKY + 5, BB_PINK},  {4, SKY, SKY + 1},       {6, SKY + 1, SKY},
    {9, SKY + 2, BB_RED},   {12, SKY + 2, BB_BROWN}, {14, BB_RED, BB_PINK},
    {15, SKY + 4, BB_PINK}, {17, SKY + 6, BB_PINK},  {19, SKY + 3, BB_BROWN},
    {22, SKY + 6, BB_RED}};
  static const unsigned char *const sky[7] = {
    room_sky_high, room_sky_middle, room_sky_low, room_ground,
    room_people,   room_top,        room_front};
  const unsigned char *band = bands[0];
  unsigned char i, bg, ink;
  for (i = 0; i < 10; ++i, band += 3) {
    bg = band[1];
    if (bg >= SKY) bg = sky[bg - SKY][stg];
    ink = band[2];
    if (ink >= SKY) ink = sky[ink - SKY][stg];
    bb_split_mc(i, band[0], bg, border, BB_BLACK, ink);
  }
}

static void show_room(unsigned char room, unsigned char stg) {
  bb_lights(0);
  bb_spr_all_hide();
  bb_room(room);
  set_sky(stg, BB_BLACK);
  bb_splits_on(10);
}

/* The other stages: what stands there in rows 4 to 11, over the docks' cranes, town and sun. */
static void draw_skyline(unsigned char stg) {
  static const unsigned char *p;
  static unsigned char x, y, tile, ink;
  p = BB_SPARE_2 + 4 * 40;
  for (y = 4; y < 12; ++y)
    for (x = 0; x < 40; ++x) {
      tile = *p++;
      ink = bb_tile_color[tile];
      if ((unsigned char)(tile - TILE_SOLID) < 3) /* a hill */
        ink = room_hills[stg];
      bb_set_tile_col(x, y, tile, ink);
    }
  if (room_people[stg] != BB_BLUE) /* no water, so no waves */
    for (x = 0; x < 80; ++x)
      if ((BB_COLOR[600 + x] & 15) == BB_CYAN) BB_SCREEN[600 + x] = 32;
}

/* The name painted in the stage's room, in its place in the bar */
static void show_name(void) {
  bb_text(15, 3, "          ", BB_WHITE);
  memcpy(BB_SCREEN + 135, BB_SPARE_2 + 135, 10);
}

static void setup_stage(unsigned char stg) {
  show_room(ROOM_ARENA, stg);
  bb_room_get(stg, BB_SPARE_2);
  if (stg != ROOM_THE_DOCKS) draw_skyline(stg);
  bb_set_tile_col(3, 3, TILE_COIN, BB_YELLOW);
  draw_face(0, 1);
  draw_spirit(0);
  if (gstate == GS_BONUS) {
    say(W_BONUS);
  } else {
    draw_face(1, 37);
    draw_spirit(1);
    show_name();
  }
  draw_hud();
  bb_lights(1);
}

/* ── Rounds ── */

/* What is 0 for both fighters when a round starts */
static unsigned char *const fresh[] = {
  fst,        ftimer,       fatk,       fatk_kind,  fatk_age,  fatk_weak,
  fatk_fin,   fbase_dmg,    fhit,       fhit_clean, fflurry_n, air_jkick,
  buf_atk,    blows_landed, last_trick, run_len,    run_seq,   combo_hits,
  recent_dec, been_dizzy,   web_hits,   fbon,       bro_used,  bro_left,
  bro_wait,   bro_on,       bro_came,   last_blow,  fsuper,    lofted};

static void place_fighters(int x0, int x1) {
  unsigned char i;
  for (i = 0; i < sizeof fresh / sizeof *fresh; ++i)
    fresh[i][0] = fresh[i][1] = 0;
  memset(timers, 0, sizeof timers);
  memset(pushes, 0, sizeof pushes);
  fx[0] = x0;
  fx[1] = x1;
  for (i = 0; i < 2; ++i) {
    fy[i] = FLOOR_SUB;
    fvx[i] = fvy[i] = 0;
    fhp[i] = roster[fid[i]].hp;
    facing[i] = i;
    recent_dmg[i] = 0;
  }
  spark_t = flash_t = 0;
}

/* The words before a round stand on clear pieces of rows 8, 10 and 12; `back`: what was there again. */
#define under BB_SPARE_2 /* only the name is still needed there */
static void clear_sky(unsigned char back) {
  static unsigned char i, k;
  static unsigned int at;
  at = 8 * 40 + 13;
  for (i = 0; i < 42; ++i) {
    k = i + 42;
    if (back) {
      BB_SCREEN[at] = under[i];
      BB_COLOR[at] = under[k];
    } else {
      under[i] = BB_SCREEN[at];
      under[k] = BB_COLOR[at];
      BB_SCREEN[at] = 32;
    }
    at += i == 13 || i == 27 ? 80 - 13 : 1;
  }
}

static void show_beaten(unsigned char y) {
  bb_text(15, y, "BEATEN", BB_WHITE);
  bb_num(22, y, beaten, beaten > 9 ? 2 : 1, BB_WHITE);
}

static void start_round(void) {
  unsigned char stg = roster[fid[1]].stage;
  place_fighters(STAGE_LEFT + 768, STAGE_RIGHT - 768);
  round_timer = ROUND_TIME;
  first_blow = shout_t = fruit_spawned = fruit_on = 0;
  ai_joy = ai_press = expected = 0;
  memset(habits, 0, sizeof habits);
  ai_timer = ai_think_frames(bout);
  gstate = GS_BOW;
  gtimer = BOW_TIME;
  setup_stage(stg);
  clear_sky(0);
  if (shadow == 1) {
    say(W_SHADOW);
  } else if (mode == MODE_SURVIVE) {
    show_beaten(8);
  } else if (mode == MODE_LADDER) {
    say(W_OF_13);
    bb_num(19, 8, bout + 1, bout > 8 ? 2 : 1, BB_WHITE);
  }
  if (rounds_won && rounds_lost) {
    say(W_FINAL);
  } else {
    say(W_ROUND);
    bb_num(22, 10, rounds_won + rounds_lost + 1, 1, BB_YELLOW);
  }
  bb_music(room_tune[stg]);
}

static void start_fight(void) {
  rounds_won = rounds_lost = spirit[1] = 0;
  if (mode == MODE_VS) spirit[0] = 0;
  if (shadow == 1)
    fid[1] = fid[0];
  else if (mode == MODE_LADDER)
    fid[1] = ladder[bout];
  else if (mode == MODE_SURVIVE) /* round and round */
    fid[1] = ladder[beaten % LADDER_LEN];
  else if (mode == MODE_TRAIN)
    fid[1] = rival();
  start_round();
}

static void start_ladder(void) {
  points = 0;
  bout = beaten = shadow = spirit[0] = 0;
  build_ladder(fid[0]);
}

static void start_bonus(unsigned char n) {
  unsigned char i;
  bonus_n = barrels_left = n;
  barrels_broken = 0;
  round_timer = BONUS_TIME;
  place_fighters(STAGE_LEFT + 320, STAGE_RIGHT + 1000);
  for (i = 0; i < n; ++i) {
    bar_x[i] = STAGE_LEFT + 1100 + i * (n == CAR ? 768 : 480);
    bar_y[i] = FLOOR_SUB + 256;
    if (n < 10) {
      bar_st[i] = 1;
      /* 3 light blows or 2 heavy ones; the car 9 or 6 each */
      bar_hp[i] = n == CAR ? 18 : 6;
    } else {
      bar_st[i] = 2;
      bar_hp[i] = 1;
    }
  }
  bar_drop_t = 25;
  gstate = GS_BONUS;
  setup_stage(ROOM_THE_DOCKS);
}

/* ── Hits ── */

/* Returns 1 if def is against the wall. */
/* A blow drives the two apart, and the next of a run steps in after it. */
#define PUSH 200 /* 12 pixels, a seventh of a height */
static unsigned char apply_knockback(unsigned char atk, unsigned char on,
                                     int push) {
  unsigned char def = on;
  int by = ahead(atk, push), x = fx[def] += by;
  keep_on_stage(def);
  if (fx[def] == x) return 0;
  fx[atk] -= by; /* the attacker is pushed back */
  keep_on_stage(atk);
  return 1;
}

static void lose(unsigned char atk, unsigned char def, unsigned int dmg) {
  fhp[def] = fhp[def] > dmg ? fhp[def] - dmg : 0;
  if (atk == 0) points += dmg;
}

/* What a blow was, in the stage's place in the bar for a while */
static void shout(const char *s) {
  bb_text(15, 3, s, BB_YELLOW);
  shout_t = 60;
}

/* Fighter p is in this state (ST_) for so many frames. */
static void set_state(unsigned char p, unsigned char st, unsigned char frames) {
  fst[p] = st;
  ftimer[p] = frames;
}

/* A blow of a kind (HIT_) by `by` reaches `on`. Returns 1 if it lands. */
static unsigned char deal_hit(unsigned char by, unsigned char on,
                              unsigned char base, unsigned char how) {
  unsigned char atk = by, def = on, kind = how;
  unsigned int dmg;
  unsigned int strong = base * roster[fid[atk]].str_pct;
  unsigned char gain, air = lofted[def] && fvy[def] > 0;

  if (!air && (invuln_t[def] || fst[def] == ST_DOWN)) return 0;
  if (fsuper[def] && fst[def] == ST_ATK &&
      fatk_age[def] < atk_startup[ATK_TRICK1])
    return 0; /* a super on its way out */

  if (!(kind & (HIT_SURE | HIT_LASER))) {
    if (fst[def] == ST_COUNTER) { /* turns the blow and floors the attacker */
      fst[def] = fst[atk] = ST_IDLE;
      ftimer[def] = 0;
      gain_spirit(def, 25);
      deal_hit(def, atk, 16,
               HIT_KNOCK | HIT_TRICK | HIT_SURE | HIT_HEAVY |
                 (fatk_weak[def] ? HIT_WEAK : 0));
      return 0;
    }
    if (parry_t[def]) { /* turns it aside, and the attacker is open */
      parry_t[def] = 0;
      gain_spirit(def, 25);
      set_state(atk, ST_STUN, 25);
      bb_sfx(SFX_BLOCK);
      return 0;
    }
  }

  if (kind & HIT_LASER && (fst[def] == ST_CROUCH || fst[def] == ST_LGUARD))
    return 0; /* it goes over */

  dmg = (strong + 50) / 100;
  if ((kind & (HIT_TRICK | HIT_WEAK)) == (HIT_TRICK | HIT_WEAK)) dmg /= 2;

  if (!(kind & HIT_SURE) &&
      fst[def] == (kind & HIT_LOW ? ST_LGUARD : ST_GUARD)) {
    bb_sfx(SFX_BLOCK);
    apply_knockback(atk, def, 96);
    lose(atk, def, kind & HIT_LASER ? 9 : kind & HIT_TRICK ? dmg / 6 : 0);
    draw_hud();
    return 0;
  }

  fhit_clean[atk] = 1;
  ++blows_landed[atk];
  gain = fatk[atk] == last_blow[atk] ? 1 : 8;
  last_blow[atk] = fatk[atk];
  if (fatk_fin[atk]) gain += 20;

  if (kind & HIT_LASER) {
    dmg = fid[def] == F_DRAKE ? 19 : fhp[def]; /* only Drake lives through it */
  } else {
    if (fid[atk] == F_DRAKE && fid[def] == F_ZENITH) dmg = strong * 5 / 200;
    if (!bolt_hits && fst[def] == ST_ATK &&
        fatk_age[def] <= atk_startup[fatk[def]] + 2) {
      shout(" COUNTER! "); /* before it was over */
      gain += 12;
      dmg = fid[atk] == F_DRAKE ? (strong * 3 + 100) / 200 : dmg * 5 / 4;
    }
    if (fhp[atk] * 4 <= roster[fid[atk]].hp) dmg = dmg * 6 / 5; /* rage */
    if (combo_hits[def] == 1)
      dmg = (dmg * 3 + 2) / 4;
    else if (combo_hits[def])
      dmg = (dmg + 1) / 2;
  }
  if (dmg == 0 && base) dmg = 1;

  bb_sfx(SFX_HIT);
  lose(atk, def, dmg);
  if (atk == 0) {
    points += combo_hits[1] * dmg; /* twice for the second in a row ... */
    if (!first_blow) points += 50;
    if (fatk_fin[0]) points += 100;
    fatk_fin[0] = 0;
  }
  if (!first_blow) shout("FIRST HIT!");
  first_blow = 1;
  if (air) {
    shout(" AIR HIT! ");
    gain += 15;
    kind |= HIT_KNOCK;
  }
  if (mode == MODE_TRAIN && def == 1 && fhp[1] < 20) fhp[1] = roster[fid[1]].hp;

  ++combo_hits[def];
  recent_dmg[def] += dmg;
  if (web_t[def] && ++web_hits[def] >= 2) web_t[def] = web_hits[def] = 0;

  if (kind & HIT_KNOCK) {
    set_state(def, ST_DOWN, 50);
    invuln_t[def] = 52;
    if (fatk[atk] == ATK_THROW) throw_cd[def] = 125;
    lofted[def] = 0;
    if (!air && (fatk[atk] == ATK_UPPER || fatk_kind[atk] == TRK_RISE)) {
      lofted[def] = 1;
      fvy[def] = -64;
    } else if (fid[atk] == F_ZENITH) { /* sent flying */
      fvy[def] = -46;
      fvx[def] = ahead(atk, 64);
    }
  } else {
    if (kind & HIT_HEAVY) stagger_t[def] = 75;
    if (!been_dizzy[def] && recent_dmg[def] >= 50) {
      been_dizzy[def] = 1;
      shout("  DIZZY!  ");
      set_state(def, ST_DIZZY, 75);
    } else {
      set_state(def, ST_HURT, atk_stun[fatk[atk]]);
    }
  }
  if (apply_knockback(atk, def, fatk_kind[atk] == TRK_FLURRY ? 16 : PUSH) &&
      (fatk[atk] == ATK_THROW || fatk_kind[atk] == TRK_GRAB)) {
    shout("WALL CRASH");
    lose(atk, def, 5);
    gain += 15;
  }
  gain_spirit(atk, gain);

  spark_x = ((fx[def] * 3 + fx[atk]) >> 6) + 24; /* where they meet */
  spark_y = (fy[def] >> 4) - 12;
  spark_t = (bb_frames - 1) | 1; /* the frame it began: never 0 */
  flash_t = fhp[def] ? 2 : 6;
  draw_hud();
  return 1;
}

/* ── The stick and the attacks ── */

/* The last pushes of each stick, the newest in the lowest two bits. They are the way to the tricks: one after the
 * other, each within a third of a second of the last, and nothing else between. */
enum { PUSH_NONE, PUSH_DOWN, PUSH_FWD, PUSH_BACK };
#define PUSHES(a, b, c) ((a) << 4 | (b) << 2 | (c))
#define PUSH_GAP        16

static void record_stick(unsigned char who, unsigned char stick) {
  unsigned char p = who, joy = stick;
  unsigned char push = joy & FWD(p) ? PUSH_FWD : joy & BACK(p) ? PUSH_BACK : 0;
  if (push_age[p] < 255) ++push_age[p];
  if (joy & BB_UP) {
    pushes[p] = push_held[p] = 0;
    return;
  }
  if (joy & BB_DOWN) {
    /* a stick rolls through the corner from down to forwards; other corners are no push at all */
    if (!push)
      push = PUSH_DOWN;
    else if (push != PUSH_FWD || push_held[p] != PUSH_DOWN)
      return;
  }
  if (push == push_held[p]) return;
  push_held[p] = push;
  if (!push) return;
  if (push_age[p] > PUSH_GAP) pushes[p] = 0;
  pushes[p] = pushes[p] << 2 | push;
  push_age[p] = 0;
}

/* The trick the stick has just asked for, or none: with either button, as a joystick has only the one. The longest
 * first: the third ends like the first. */
static unsigned char trick_asked(unsigned char p) {
  unsigned char last = pushes[p] & 15, trick = ATK_NONE;
  if (push_age[p] > PUSH_GAP) return ATK_NONE;
  if ((pushes[p] & 63) == PUSHES(PUSH_BACK, PUSH_DOWN, PUSH_FWD))
    trick = ATK_TRICK3;
  else if (last == PUSHES(0, PUSH_DOWN, PUSH_FWD))
    trick = ATK_TRICK1;
  else if (last == PUSHES(0, PUSH_DOWN, PUSH_BACK))
    trick = ATK_TRICK2;
  if (trick) pushes[p] = 0;
  return trick;
}

static void start_trick(unsigned char who, unsigned char slot) {
  unsigned char p = who, opp = p ^ 1, trk = roster[fid[p]].trick[slot];
  fatk_kind[p] = trk;
  last_trick[p] = slot + 1;
  if (trick_cd[p] && !fsuper[p]) fatk_weak[p] = 1;
  trick_cd[p] = 100;
  if (mode == MODE_TRAIN && p == 0) train_done |= 1 << slot;
  bb_sfx(SFX_SPEC);
  fbase_dmg[p] = trk_dmg[trk];
  if (fsuper[p]) {
    fbase_dmg[p] *= 2;
    spirit[p] = 0;
    draw_spirit(p);
    shout("  SUPER!  ");
    flash_t = 8;
  }
  ftimer[p] = trk_time[trk];

  switch (trk) {
  case TRK_COUNTER:
    fst[p] = ST_COUNTER;
    break;
  case TRK_STEP: /* behind the opponent's back */
    fx[p] = fx[opp] + ahead(p, 384);
    keep_on_stage(p);
    break;
  case TRK_BROTHERS:
    if (bro_used[p]) break;
    bro_used[p] = 1;
    bro_left[p] = 3;
    bro_wait[p] = 5;
    break;
  case TRK_RISE:
    fvy[p] = -60;
    break;
  case TRK_CHARGE:
  case TRK_SLIDE:
  case TRK_LEAP:
    fvx[p] = ahead(p, 56);
  }
}

static void start_attack(unsigned char who, unsigned char blow,
                         unsigned char weak) {
  unsigned char p = who, opp = p ^ 1, atk = blow;

  if (p == 0) {
    expected = bout > 1 ? habits[atk] : 0;
    ai_notice(habits, sizeof habits, atk);
  }
  /* The next blow of a run steps in after the body the last one pushed back. */
  if (fhit_clean[p] && run_t[p]) fx[p] += ahead(p, PUSH);
  fatk[p] = atk;
  fsuper[p] = atk == ATK_TRICK1 && spirit[p] == SPIRIT_FULL;
  fatk_weak[p] = weak && !fsuper[p];
  fatk_kind[p] = TRK_NONE;
  fatk_fin[p] = fatk_age[p] = fhit[p] = fhit_clean[p] = fflurry_n[p] = 0;
  fst[p] = ST_ATK;

  if (atk >= ATK_TRICK1) {
    start_trick(p, atk - ATK_TRICK1);
    return;
  }

  if (atk == ATK_LPUNCH && fy[p] == FLOOR_SUB && fy[opp] == FLOOR_SUB &&
      throw_cd[opp] == 0 && gstate == GS_FIGHT &&
      gap <= nearest() + throw_reach)
    atk = ATK_THROW;

  if (atk == ATK_LPUNCH || atk == ATK_LKICK) { /* runs of buttons */
    if (run_t[p] == 0 || run_len[p] >= 3) run_len[p] = run_seq[p] = 0;
    run_seq[p] |= (atk == ATK_LPUNCH ? CB_P : CB_K) << (run_len[p] * 2);
    ++run_len[p];
    run_t[p] = 36;
    if (run_seq[p] == COMBO3(CB_K, CB_K, 0)) atk = ATK_ROUNDHOUSE;
    if (run_seq[p] == COMBO3(CB_P, CB_P, CB_P)) atk = ATK_HOOK;
    if (run_seq[p] == COMBO3(CB_K, CB_K, CB_K)) atk = ATK_SPINKICK;
    if (run_seq[p] == roster[fid[p]].combo) {
      fatk_fin[p] = 1;
      if (mode == MODE_TRAIN && p == 0) train_done |= 8;
    }
  }

  if (atk == ATK_JKICK) air_jkick[p] = 1;
  if (atk == ATK_FLYKICK) { /* across a third of the stage */
    fvx[p] = ahead(p, 46);
    fvy[p] = -50;
  }

  fatk[p] = atk;
  fbase_dmg[p] = atk_dmg[atk];
  ftimer[p] = atk_startup[atk] + 2 + atk_recovery[atk];
}

static unsigned char pick_attack(unsigned char p, unsigned char stick,
                                 unsigned char jp) {
  unsigned char joy = stick, kick = jp & BTN_KICK, fwd = joy & FWD(p), trick;
  if (!(jp & BTN_BOTH)) return ATK_NONE;

  if ((joy & BTN_BOTH) == BTN_BOTH) return ATK_TRICK1; /* (a weak one) */
  if (fy[p] < FLOOR_SUB) return kick ? ATK_JKICK : ATK_JPUNCH;

  trick = trick_asked(p);
  if (trick) return trick;

  if (kick)
    return joy & BB_DOWN ? ATK_SWEEP
           : joy & BB_UP ? ATK_HKICK
           : fwd         ? ATK_FLYKICK
                         : ATK_LKICK;
  if (joy & BB_UP) return fwd ? ATK_UPPER : ATK_HPUNCH;
  return joy & BB_DOWN ? ATK_LKICK : ATK_LPUNCH;
}

static void control_fighter(unsigned char who, unsigned char stick,
                            unsigned char jp) {
  unsigned char p = who, joy = stick, fwd = FWD(p), back = BACK(p), req, weak;
  int spd, step;

  record_stick(p, joy);
  if (web_t[p]) return;
  weak = (joy & BTN_BOTH) == BTN_BOTH;

  if (ftimer[p]) {
    if (fst[p] == ST_ATK) {
      ++fatk_age[p];
      req = pick_attack(p, joy, jp);
      if (req) {
        /* a quick blow that landed can go straight into a harder one; others wait */
        if (fhit_clean[p] && (fatk[p] == ATK_LPUNCH || fatk[p] == ATK_LKICK) &&
            ((req >= ATK_HPUNCH && req <= ATK_UPPER) || req >= ATK_TRICK1)) {
          start_attack(p, req, weak);
          return;
        }
        buf_atk[p] = req;
        buf_t[p] = 10;
      }
    }
    if (--ftimer[p] == 0) {
      if (fst[p] == ST_ATK && !fhit[p] && spirit[p] < SPIRIT_FULL) {
        spirit[p] = spirit[p] > 8 ? spirit[p] - 8 : 0; /* it met nothing */
        draw_spirit(p);
      }
      fst[p] = ST_IDLE;
      fsuper[p] = 0;
      fatk[p] = ATK_NONE;
      fatk_kind[p] = TRK_NONE;
      fvx[p] = 0;
      combo_hits[p] = 0;
      if (buf_t[p]) {
        buf_t[p] = 0;
        start_attack(p, buf_atk[p], 0);
      }
    }
    return;
  }

  if (jp & fwd && !(joy & (BB_UP | BB_DOWN | BTN_BOTH)) && fy[p] == FLOOR_SUB)
    parry_t[p] = 6;

  req = pick_attack(p, joy, jp);
  if (req) {
    start_attack(p, req, weak);
    return;
  }
  if (fy[p] < FLOOR_SUB) return; /* a jump cannot be steered */

  spd = roster[fid[p]].walk_spd;
  if (stagger_t[p]) spd >>= 1;
  fst[p] = ST_IDLE;
  step = 0;
  if (joy & back) {
    spd = (spd * 3 + 2) / 4;
    step = -ahead(p, spd);
    fst[p] = joy & BB_DOWN ? ST_LGUARD : ST_GUARD;
    if (!(joy & BB_DOWN) && fst[p ^ 1] != ST_ATK) fx[p] += step;
  } else if (joy & BB_DOWN) {
    fst[p] = ST_CROUCH;
  } else if (joy & fwd) {
    fx[p] += step = ahead(p, spd);
  }

  if (jp & BB_UP) {
    fvy[p] = -(int)roster[fid[p]].jump_v0;
    fvx[p] = step;
  }
}

/* In reach: how often each fighter picks each of these, in a hundred (a quick punch from close by is a throw). The
 * buttons, and the stick with them (BB_RIGHT stands for forwards). */
/* clang-format off */
static const unsigned char mixes[ROSTER][9] = {
  /* quick punch and kick, sweep, high kick, hard punch, uppercut, trick, jump, guard */
  {24, 13, 18, 14, 0, 6, 12, 0, 13},   /* Ryuka */
  {36, 0, 14, 10, 14, 0, 8, 0, 18},    /* Brutus */
  {12, 22, 12, 20, 0, 0, 12, 5, 17},   /* Kestrel */
  {22, 16, 14, 12, 0, 0, 14, 6, 16},   /* Giotto */
  {22, 14, 14, 10, 0, 0, 14, 7, 19},   /* Webber */
  {26, 0, 18, 14, 20, 0, 8, 0, 14},    /* Gamma */
  {34, 0, 16, 0, 20, 0, 10, 0, 20},    /* Zenith */
  {24, 0, 18, 16, 12, 0, 12, 0, 18},   /* Jade */
  {25, 0, 12, 16, 16, 0, 14, 0, 17},   /* Regent */
  {27, 22, 10, 16, 0, 0, 10, 0, 15},   /* Kite */
  {26, 0, 16, 14, 16, 0, 10, 0, 18},   /* Aurelia */
  {34, 0, 9, 0, 20, 10, 9, 0, 18},     /* Mack */
  {18, 10, 8, 11, 10, 7, 9, 3, 24},    /* Drake */
  {17, 14, 5, 22, 8, 0, 14, 0, 20}};   /* Lancer */
/* clang-format on */
static const unsigned char mix_button[9] = {BTN_PUNCH, BTN_KICK,  BTN_KICK,
                                            BTN_KICK,  BTN_PUNCH, BTN_PUNCH,
                                            BTN_BOTH,  BB_UP,     0};
static const unsigned char mix_stick[9] = {
  0, 0, BB_DOWN, BB_UP, BB_UP, BB_UP | BB_RIGHT, 0, BB_UP | BB_RIGHT, BB_LEFT};

static unsigned char pct(void) {
  return bb_rnd() % 100;
}

/* The opponent thinks a few times a second, and at once when a blow is coming: if the next thought is near, and sooner
 * the better it knows the blow. (Of 200 rounds in fight 7, quick punches alone won 96 in a hundred before it knew any,
 * and 59 now; a mix of blows and guarding, 55 and 51.) */
static void ai_step(void) {
  unsigned char jp = ai_press, i, stick = 0, cross = 0, struck;
  signed char sharp, r;
  unsigned char mine = reach_of(1), theirs = reach_of(0) + 8;
  if (ai_timer) --ai_timer;
  struck = fst[0] == ST_ATK && gap < theirs;
  if (mode == MODE_TRAIN) {
    ai_joy = jp = 0;
  } else if (!ai_timer || (struck && ai_timer < 6 + (expected >> 4))) {
    ai_timer = ai_think_frames(bout);
    jp = 0;
    sharp = ai_sharp();
    r = pct();
    if (fy[1] < FLOOR_SUB) {
      jp = BTN_KICK;
    } else if (r < -sharp) {
      /* it hesitates */
    } else if (fst[0] == ST_DIZZY || web_t[0]) { /* an open door */
      if (gap <= mine)
        stick = BB_UP, jp = BTN_KICK;
      else
        stick = BB_RIGHT;
    } else if (fy[0] < FLOOR_SUB && gap <= mine) { /* one that jumps in */
      if (r < 40 + sharp / 2)
        stick = BB_UP, jp = BTN_KICK;
      else
        stick = BB_LEFT;
    } else if (struck) {
      if (pct() <
          ai_guard_pct(kind_of(0) & (HIT_HEAVY | HIT_KNOCK | HIT_TRICK)))
        stick = kind_of(0) & HIT_LOW ? BB_LEFT | BB_DOWN : BB_LEFT;
      else if (gap <= mine)
        jp = BTN_PUNCH;
      else
        cross = 1;
    } else if (gap > mine) {
      stick = BB_RIGHT;
      if (gap > 115 && r < 20 && roster[fid[1]].trick[0] == TRK_BOLT)
        jp = BTN_BOTH;
      else if (gap < theirs || r > 90)
        cross = 1;
    } else if (fst[0] <= ST_LGUARD && fst[0] && r < 40 + sharp / 2) {
      jp = BTN_KICK; /* over a low guard, under a high one */
      stick = fst[0] == ST_LGUARD ? BB_UP : BB_DOWN;
      if (gap <= nearest() + throw_reach) jp = BTN_PUNCH, stick = 0;
    } else {
      i = ai_draw(mixes[fid[1]], 9, bb_rnd());
      stick = mix_stick[i];
      jp = mix_button[i];
    }
    if (cross) {
      /* Inside the other's reach but outside its own: the gap is crossed, not walked, or a fighter with short arms
       * never lands a blow. */
      stick = BB_RIGHT;
      r = pct();
      if (r < 34) {
        jp = BTN_KICK; /* the flying kick */
      } else if (r < 60) {
        /* a trick; but the boss's is the laser, which ends the round */
        if (fid[1] != F_ZENITH) jp = BTN_BOTH, stick = 0;
      } else if (r < 74) {
        jp = BB_UP;
      }
    }
    if (jp == BTN_BOTH && fid[1] == F_ZENITH && round_timer > ROUND_TIME - 200)
      stick = BB_RIGHT, jp = 0; /* he does not begin a round with the laser */
    ai_joy = stick & (BB_UP | BB_DOWN);
    if (stick & BB_LEFT) ai_joy |= BACK(1);
    if (stick & BB_RIGHT) ai_joy |= FWD(1);
  }
  ai_press = jp; /* until the next thought: it may be reeling just now */
  control_fighter(1, ai_joy | jp, jp);
  /* A thought is one blow, and up the ladder more and more often a run of them. */
  if (fst[1] == ST_ATK && !fatk_age[1] && pct() >= bout * 40) ai_press = 0;
}

/* ── What moves ── */

static void hit_barrels(unsigned char p) {
  unsigned char i, dmg = kind_of(p) & (HIT_HEAVY | HIT_TRICK) ? 3 : 2;
  int ax = fx[p] + ahead(p, reach_of(p) * 16);

  for (i = 0; i < bonus_n; ++i) {
    if (bar_st[i] != 1 ||
        (bb_abs(ax - bar_x[i]) >= 512 && bb_abs(fx[p] - bar_x[i]) >= 512))
      continue;
    fhit[p] = 1;
    bb_sfx(SFX_HIT);
    if (bar_hp[i] > dmg) {
      bar_hp[i] -= dmg;
      return;
    }
    bar_st[i] = 0;
    --barrels_left;
    points += 100;
    if (++barrels_broken == bonus_n) points += 300 + round_timer / 50 * 10;
    return;
  }
}

static void strike(unsigned char who) {
  unsigned char p = who, opp = p ^ 1, trk = fatk_kind[p],
                age = fatk_age[p] - atk_startup[fatk[p]], kind;
  unsigned char reach;

  if (trk == TRK_FLURRY) { /* six blows, and the last one floors */
    if (fatk_age[p] < 4 || fatk_age[p] & 3 || fflurry_n[p] == 6) return;
  } else if (fhit[p] ||
             age > 4) { /* (before its time, age is a large number) */
    return;
  }
  kind = kind_of(p);
  reach = reach_of(p);
  if (gstate == GS_BONUS) {
    hit_barrels(p);
    return;
  }
  if (trk == TRK_BOLT || trk == TRK_DRIVEBY) {
    fhit[p] = fbon[p] = 1;
    fb_web[p] = fid[p] == F_WEBBER;
    fb_weak[p] = fatk_weak[p];
    fb_super[p] = fsuper[p];
    fbx[p] = fx[p] + 64 + ahead(p, 256);
    fbvx[p] = ahead(p, 80);
    return;
  }
  if (kind & HIT_LONG) reach += 16;
  if (trk == TRK_QUAKE) { /* this and the laser are felt all over the stage */
    fhit[p] = 1;
    if (fy[opp] != FLOOR_SUB) return;
  } else if (trk != TRK_LASER) {
    if (gap > reach || (fatk[p] == ATK_LPUNCH && fy[opp] < FLOOR_SUB - 160))
      return;
  }
  if (trk == TRK_FLURRY) {
    if (++fflurry_n[p] == 6) kind |= HIT_KNOCK;
  } else {
    fhit[p] = 1;
  }
  deal_hit(p, opp, fbase_dmg[p], kind);
}

static void update_fighter(unsigned char who) {
  unsigned char i, p = who,
                   opp = p ^ 1; /* (locals are much faster than arguments) */

  for (i = p; i < sizeof timers; i += 2)
    if (timers[i]) --timers[i];
  if (recent_dmg[p] && ++recent_dec[p] >= 12) {
    recent_dec[p] = 0;
    --recent_dmg[p];
  }

  fx[p] += fvx[p];
  if (fy[p] < FLOOR_SUB || fvy[p] < 0) {
    fy[p] += fvy[p];
    fvy[p] += gravity;
    if (fy[p] >= FLOOR_SUB) {
      fy[p] = FLOOR_SUB;
      fvy[p] = fvx[p] = 0;
      lofted[p] = 0;
      if (fid[p] == F_GAMMA && air_jkick[p] && gstate == GS_FIGHT &&
          fy[opp] == FLOOR_SUB)
        deal_hit(p, opp, 4,
                 HIT_LOW | HIT_KNOCK | HIT_SURE |
                   HIT_HEAVY); /* the floor shakes */
      air_jkick[p] = 0;
      if (fst[p] == ST_ATK && fatk[p] >= ATK_JPUNCH && fatk[p] <= ATK_FLYKICK)
        set_state(p, ST_IDLE, 0);
    }
  }
  keep_on_stage(p);
  if (fst[p] == ST_ATK) strike(p);
}

static void update_projectiles(void) {
  unsigned char p, opp;

  if (fbon[0] && fbon[1] && bb_abs(fbx[0] - fbx[1]) < 256) {
    p = fb_super[0]; /* a super's breaks the other and flies on */
    fbon[0] = p > fb_super[1];
    fbon[1] = fb_super[1] > p;
    bb_sfx(SFX_BLOCK);
  }

  for (p = 0; p < 2; ++p) {
    opp = p ^ 1;
    if (fbon[p]) {
      fbx[p] += fbvx[p];
      if (fbx[p] < STAGE_LEFT - 256 || fbx[p] > STAGE_RIGHT + 256) fbon[p] = 0;
      /* (its two pictures' mirror images are in between) */
      effect(SPR_FIREBALL + (bb_frames >> 1 & 2) + (fbvx[p] < 0),
             (fbx[p] >> 4) + 24, FLOOR_Y - 8,
             fb_super[p] ? BB_CYAN
             : fb_web[p] ? BB_WHITE
                         : BB_YELLOW);
      if (bb_abs(fbx[p] - fx[opp]) < 320 && fy[opp] > FLOOR_SUB - 320) {
        fbon[p] = 0;
        bolt_hits = 1;
        if (deal_hit(p, opp, fb_super[p] ? 32 : 16,
                     fb_weak[p] ? HIT_TRICK | HIT_WEAK : HIT_TRICK) &&
            fb_web[p]) {
          web_t[opp] = 250;
          web_hits[opp] = 0;
        }
        bolt_hits = 0;
      }
    }

    if (bro_left[p]) {
      if (bro_wait[p]) {
        --bro_wait[p];
      } else if (!bro_on[p]) {
        --bro_left[p];
        bro_on[p] = 1;
        bro_x[p] = facing[p] ? STAGE_RIGHT : STAGE_LEFT;
        bro_vx[p] = ahead(p, 112);
        bro_wait[p] = 30;
      }
    }
    if (bro_on[p]) {
      bro_x[p] += bro_vx[p];
      effect(SPR_STAR_2, (bro_x[p] >> 4) + 24, FLOOR_Y + 12, BB_GREEN);
      if (bb_abs(bro_x[p] - fx[opp]) < 256) {
        if (fy[opp] == FLOOR_SUB) deal_hit(p, opp, 10, HIT_LOW);
      } else if (bro_x[p] >= STAGE_LEFT - 128 &&
                 bro_x[p] <= STAGE_RIGHT + 128) {
        continue;
      }
      bro_on[p] = 0;
      ++bro_came[p];
    }
  }
}

static void update_fruit(void) {
  /* cherries, strawberry, orange, apple, melon ...: better ones up the ladder */
  static const unsigned char worth[8] = {1, 3, 5, 7, 10, 20, 30, 50};
  static const unsigned char ink[8] = {BB_RED,   BB_PINK,   BB_ORANGE, BB_RED,
                                       BB_GREEN, BB_YELLOW, BB_YELLOW, BB_CYAN};
  unsigned char kind = (bout * 3 + rounds_won + rounds_lost) & 7;
  unsigned char p, full;
  if (!fruit_spawned && round_timer && round_timer <= FRUIT_AT) {
    fruit_spawned = fruit_on = 1;
    fruit_t = FRUIT_LIFE;
  }
  if (!fruit_on) return;
  if (--fruit_t == 0) fruit_on = 0;
  effect(SPR_APPLE, (FRUIT_X >> 4) + 24, FLOOR_Y + 14, ink[kind]);
  for (p = 0; p < 2; ++p) {
    if (bb_abs(fx[p] - FRUIT_X) >= 128 || fy[p] != FLOOR_SUB) continue;
    full = roster[fid[p]].hp;
    fhp[p] += full / 8;
    if (fhp[p] > full) fhp[p] = full;
    if (p == 0) points += worth[kind] * 10;
    fruit_on = 0;
    bb_sfx(SFX_BLOCK);
    draw_hud();
    return;
  }
}

static void update_bonus(void) {
  unsigned char i;
  --round_timer;
  if (bar_drop_t) --bar_drop_t;

  for (i = 0; i < bonus_n; ++i) {
    if (bar_st[i] == 2 && bar_drop_t == 0) {
      bar_st[i] = 1;
      bar_x[i] = STAGE_RIGHT - 256;
      bar_y[i] = 48 * 16;
      bar_vy[i] = 0;
      bar_drop_t = 75;
    }
    if (bonus_n == CAR) { /* what is wrecked sags, and is dark */
      effect(SPR_CAR_BACK + i, (bar_x[i] >> 4) + 12,
             (bar_y[i] >> 4) + (bar_st[i] ? 1 : 7),
             !bar_st[i]       ? BB_DARKGREY
             : bar_hp[i] < 10 ? BB_ORANGE
                              : BB_CYAN);
      continue;
    }
    if (bar_st[i] != 1) continue;
    if (bar_y[i] < FLOOR_SUB + 256) {
      bar_vy[i] += 4;
      bar_y[i] += bar_vy[i];
      if (bar_y[i] > FLOOR_SUB + 256) bar_y[i] = FLOOR_SUB + 256;
    } else if (bonus_n == 10) { /* the falling ones roll on */
      bar_x[i] -= 32;
      if (bar_x[i] < STAGE_LEFT - 128) {
        bar_st[i] = 0;
        --barrels_left;
      }
    }
    effect(SPR_BARREL, (bar_x[i] >> 4) + 12, (bar_y[i] >> 4) + 1, BB_ORANGE);
  }

  if (round_timer == 0 || barrels_left == 0) {
    bonus_n = 0;
    ++bout;
    start_fight();
  }
}

/* ── The fighters' pictures ── */

/* All sprites are twice as big: each fighter's black outline in two halves (0, 1 and 2, 3), then the colours under
 * them (4, 5 and 6, 7). Effects borrow the outlines'. */

#define WIDE(pose)                                                             \
  ((pose) == POSE_DOWN ||                                                      \
   (pose) == POSE_SWEEP) /* its halves are side by side */

static unsigned char in_pose[2], in_left[2],
  in_id[2]; /* what a fighter's images show */
static unsigned char new_pose[2], new_left[2],
  half[2];                    /* what is on its way, and how far (0 or 2) */
static unsigned char bank[2]; /* the four images shown: 0 or 4 */
static unsigned char was_x[2];
static unsigned char falling[2]; /* how far its fall is, of 16 */

/* Two tables of 256: each byte with its pixels in reverse, hires and
 * multicolour; and two for Gamma, who is Brutus with skin in his own colour,
 * and red trousers: as is, and turned. */
#define mirror ((unsigned char (*)[256])BB_SPARE)
#define giant  (mirror + 2)

static void make_mirrors(void) {
  unsigned char i = 0, k;
  memset(mirror, 0, 512);
  do {
    for (k = 0; k < 8; ++k)
      if (i & 1 << k) {
        mirror[0][i] |= 128 >> k;
        mirror[1][i] |= k & 1 ? 256 >> k : 64 >> k;
      }
  } while (++i);
  do {
    k = ((i & i >> 1 & 0x55) << 1) | ((i ^ i >> 1) & 0x55);
    giant[0][i] = k;
    giant[1][i] = mirror[1][k];
  } while (++i);
}

static unsigned char pick_pose(unsigned char who) {
  static const unsigned char of_state[] = {
    POSE_STAND, POSE_GUARD, POSE_CROUCH, POSE_CROUCH, POSE_PUNCH,
    POSE_HURT,  POSE_DOWN,  POSE_HURT,   POSE_HURT,   POSE_GUARD};
  static const unsigned char of_attack[ATTACKS] = {
    POSE_STAND, POSE_PUNCH, POSE_SWEEP, POSE_PUNCH, POSE_KICK, POSE_SWEEP,
    POSE_UPPER, POSE_PUNCH, POSE_PUNCH, POSE_KICK,  POSE_KICK, POSE_PUNCH,
    POSE_KICK,  POSE_KICK,  POSE_PUNCH, POSE_PUNCH, POSE_PUNCH};
  unsigned char p = who, pose = of_attack[fatk[p]], x = fx[p],
                moved = x != was_x[p];
  was_x[p] = x;
  if (fhp[p] == 0 || fst[p] == ST_DOWN) {
    if (falling[p] < 16) falling[p] += 2;
    return falling[p] < 6 ? POSE_HURT : POSE_DOWN;
  }
  falling[p] = 0;
  if (fst[p] == ST_ATK)
    return fatk_age[p] >= 3 ? pose
           : WIDE(pose)     ? POSE_CROUCH
                            : POSE_GUARD; /* it draws back first */
  if (fst[p] != ST_IDLE) return of_state[fst[p]];
  if ((gstate == GS_ROUND_END || gstate == GS_CHAMPION) && fhp[p] > fhp[p ^ 1])
    return bb_frames & 16 ? POSE_UPPER : POSE_STAND; /* cheers */
  if (fy[p] != FLOOR_SUB) return POSE_JUMP;
  return moved && x & 128 ? POSE_WALK : POSE_STAND;
}

/* Get a pose into a fighter's other four images, half of it a frame, and then show those. Returns 0 if it has it. */
static unsigned char take_pose(unsigned char who, unsigned char pose,
                               unsigned char left) {
  unsigned char p = who, k = half[p], img, turn, big;
  const FighterDef *f = &roster[fid[p]];
  const unsigned char *from, *table;
  unsigned char ink = BB_BLACK;
  if (k) ink = p && fid[0] == fid[1] ? BB_DARKGREY : f->col; /* a shadow */
  if (k == 0) {
    if (pose == in_pose[p] && left == in_left[p] && fid[p] == in_id[p])
      return 0;
    new_pose[p] = pose;
    new_left[p] = left;
  }
  turn = new_left[p];
  img = SPR_P1_OVER + p * 8 + (bank[p] ^ 4) + k;
  from = bb_pictures[PIC_GI_STAND + (f->body * POSES + new_pose[p]) * 4 + k];
  if (turn && WIDE(new_pose[p])) ++img;
  table = turn ? mirror[k >> 1] : 0;
  if (k && fid[p] == F_GAMMA) table = giant[turn];
  bb_spr_load(img, from, table, ink);
  bb_spr_load(img ^ 1, from + 63, table, ink);
  half[p] = k ^ 2;
  if (k == 0) return 1;
  bank[p] ^= 4;
  in_pose[p] = new_pose[p];
  in_left[p] = turn;
  in_id[p] = fid[p];
  big = f->size_pct > 75;
  for (k = p * 2; k < 8; k += 4) {
    bb_spr_size(k, big, big);
    bb_spr_size(k + 1, big, big);
  }
  return 1;
}

/* Draw a fighter; `outline` has a bit for each half of it. */
static void place_fighter(unsigned char who, unsigned char outline) {
  unsigned char k, p = who, wide = WIDE(in_pose[p]), slot = p * 2,
                   img = SPR_P1_OVER + p * 8 + bank[p],
                   under_it = gstate == GS_BONUS ? 2 : 4; /* its colours */
  const FighterDef *f = &roster[fid[p]];
  unsigned char big = f->size_pct > 75, w = big ? 48 : 24, h = big ? 42 : 21;
  const signed char *dx = pose_dx[f->body] + in_pose[p] * 2;
  signed char d, step = 0;
  int x = (fx[p] >> 4) + 24 - (wide ? w : w >> 1), y = (fy[p] >> 4) + 36;
  y -= wide ? h : h << 1;
  if (falling[p] && fy[p] == FLOOR_SUB) /* in an arc, not where it stood */
    y -= falling[p] * (16 - falling[p]) >> 1;
  if (in_pose[p] != POSE_GUARD && fst[p] == ST_ATK) {
    /* a blow is a step to where fist or foot meets the other */
    step = gap > 63 ? 14 : gap - 50;
  }
  if (in_pose[p] == POSE_STAND && (bb_frames + slot * 8) & 32)
    ++y; /* breathes */
  for (k = 1; k < 3; ++k) {
    d = *dx;
    if (!big) d >>= 1;
    d += step;
    if (in_left[p]) d = -d;
    x += d;
    if (outline & k) {
      if (!big) bb_spr_size(slot, 0, 0); /* (effects are big) */
      bb_spr(slot, img, x, y);
    }
    slot += under_it;
    img += 2;
    if (!big || under_it == 2) bb_spr_size(slot, big, big);
    bb_spr(slot, img, x, y);
    slot -= under_it - 1;
    --img;
    x -= d;
    if (wide)
      x += w;
    else
      y += h, ++dx;
  }
}

static void draw_fighters(void) {
  static const unsigned char lent[2][4] = {
    {3, 1, 2, 0},  /* to effects */
    {4, 5, 6, 7}}; /* in the bonus round, all behind the fighter */
  const unsigned char *slots = lent[gstate == GS_BONUS];
  unsigned char p, i, s, taken = 0, loaded = 0;

  if (spark_t) {
    i = bb_frames - spark_t;
    if (i > 11)
      spark_t = 0;
    else
      effect(i & 2 ? SPR_STAR : SPR_STAR_2, spark_x, spark_y,
             i & 2 ? BB_YELLOW : BB_WHITE);
  }
  for (i = 0; i < 4; ++i) {
    s = slots[i];
    if (i < effects) {
      taken |= 1 << s;
      bb_spr_size(s, 1, 1);
      bb_spr(s, effect_img[i], effect_x[i] - 24, effect_y[i] - 21);
      bb_spr_color(s, effect_ink[i]);
    } else if (gstate == GS_BONUS) {
      bb_spr_hide(s);
    }
  }
  effects = 0;

  for (p = 0; p < (gstate == GS_BONUS ? 1 : 2); ++p) {
    i = pick_pose(p);
    if (!loaded) loaded = take_pose(p, i, facing[p]); /* the other can wait */
    place_fighter(p, ~taken >> (p * 2));
  }

  if (flash_t) {
    --flash_t;
    set_sky(roster[fid[1]].stage, !flash_t           ? BB_BLACK
                                  : fhp[0] && fhp[1] ? BB_WHITE
                                                     : BB_RED);
  }
}

/* ── From round to round ── */

/* Whose round it was, or how it was won, what it pays, and how it ended */
static void finish_round(void) {
  unsigned char i, x, w = fhp[1] > fhp[0], full = roster[fid[w]].hp;
  const char *name = roster[fid[w]].name;
  unsigned int time = round_timer / 50 * 10, vital;
  bb_sfx(SFX_KO);
  if (!w) ++rounds_won;
  if (fhp[1] >= fhp[0]) ++rounds_lost;
  for (i = 6; i<11; i += fhp[0]> fhp[1] ? 1 : 4)
    bb_text(12, i, "                ", BB_WHITE);
  if (fhp[0] == fhp[1]) {
    say(W_DRAW);
  } else if (fhp[w] == full) {
    say(W_PERFECT);
  } else if (fhp[w] * 10 <= full) {
    say(W_GREAT);
  } else {
    for (i = 6; name[i - 1] == ' '; --i);
    x = (35 - i) >> 1;
    bb_text(x, 6, name, BB_WHITE);
    bb_text(x + i + 1, 6, "WINS", BB_WHITE);
  }
  if (fhp[0] > fhp[1]) {
    vital = fhp[0] == full ? 700 : fhp[0] * 2 >= full ? 150 : 50;
    points += 200 + time + vital;
    say(W_TIME);
    bb_score(20, 7, time, 1, BB_WHITE);
    say(W_VITAL);
    bb_score(20, 8, vital, 1, BB_WHITE);
  }
  say(round_timer ? W_KO : W_TIME_UP);
  draw_hud();
  gstate = GS_ROUND_END;
  gtimer = 110;
}

/* The ladder is won: the champion at home, fist in the air, and the last one beaten bows. */
static void crown(void) {
  gstate = GS_CHAMPION;
  gtimer = 200; /* until fire counts, or the shadow comes */
  place_fighters(STAGE_LEFT + 1100, STAGE_RIGHT - 1100);
  fhp[1] = 1;
  fst[1] = ST_CROUCH;
  setup_stage(roster[fid[0]].stage);
  say(W_CHAMPION);
  say(continue_ease ? W_SINCE : W_PURE);
}

static void game_over(void) {
  gstate = GS_GAMEOVER;
  say(W_GAME_OVER);
  say(W_PRESS_FIRE);
  if (mode == MODE_SURVIVE) show_beaten(12);
}

/* One round each, on one bar: a round won gives a tenth of it back, and more for being quick. */
static void next_survivor(void) {
  unsigned int full = roster[fid[0]].hp,
               left = fhp[0] + full / 10 + round_timer / 100;
  if (rounds_won <= rounds_lost) {
    game_over();
    return;
  }
  if (beaten < 99) ++beaten;
  points += beaten * 50;
  if (bout < LADDER_LEN - 1) ++bout;
  start_fight();
  fhp[0] = left < full ? left : full;
  draw_hud();
}

static void next_round(void) {
  if (mode == MODE_SURVIVE) {
    next_survivor();
  } else if (rounds_won < 2 && rounds_lost < 2) {
    start_round();
  } else if (mode == MODE_VS) {
    gstate = GS_GAMEOVER;
  } else if (shadow == 1) { /* champion whoever wins */
    shadow = 2;
    crown();
  } else if (rounds_won < rounds_lost) {
    gstate = GS_CONTINUE;
    gtimer = CONT_TIME;
    say(W_CONTINUE);
    say(W_NO_KO);
  } else if (bout + 1 == LADDER_LEN) {
    crown();
  } else if (bout == 2) {
    start_bonus(5);
  } else if (bout == 5) {
    start_bonus(10);
  } else if (bout == 8) {
    start_bonus(CAR);
  } else {
    ++bout;
    start_fight();
  }
}

/* ── Title and choice of fighters ── */

/* The docks with the game's name in letters of quarter blocks, 3 by 4 cells each, and room for the menu. */
static void show_title(void) {
  static const char name[] = "BRAWLER";
  unsigned char k, x, y, q, a, b;
  const unsigned char *from;
  show_room(ROOM_ARENA, ROOM_THE_DOCKS);
  for (y = 12; y < 21; ++y)
    for (x = 9; x < 31; ++x) bb_set_tile(x, y, 32);
  for (k = 0; k < 7; ++k) {
    from = (const unsigned char *)bb_tile_picture(name[k] & 31);
    for (y = 5; y < 9; ++y) {
      a = *from++ << 1;
      b = *from++ << 1;
      for (x = 6 + k * 4; x < 9 + k * 4; ++x) {
        q = a >> 7 | (a >> 5 & 2) | (b >> 5 & 4) | (b >> 3 & 8);
        if (q) bb_set_tile_col(x, y, TILE_LOGO - 15 + q, BB_WHITE);
        a <<= 2;
        b <<= 2;
      }
    }
  }
  bb_lights(1);
}

static void enter_title(void) {
  show_title();
  bb_music(SONG_WALKOUT);
  gstate = GS_TITLE;
}

static void enter_select(void) {
  show_title();
  say(W_CHOOSE);
  p_confirm[0] = p_confirm[1] = 0;
  gstate = GS_SELECT;
}

/* The two who are to fight, sparring at the sides, and their names */
static void title_fighters(void) {
  static const unsigned char show[8] = {POSE_STAND, POSE_WALK,  POSE_STAND,
                                        POSE_PUNCH, POSE_STAND, POSE_GUARD,
                                        POSE_KICK,  POSE_STAND};
  static unsigned char p;
  p ^= 1; /* one each frame */
  facing[p] = p;
  take_pose(p, show[((bb_frames >> 5) + p * 3) & 7], p);
  fx[p] = p ? 252 * 16 : 20 * 16;
  fy[p] = FLOOR_SUB;
  place_fighter(p, 3);
  bb_text(p ? 31 : 3, 22, roster[fid[p]].name,
          gstate == GS_SELECT && p_confirm[p] ? BB_YELLOW : BB_WHITE);
}

static void step_title(void) {
  static const char names[MODES][11] = {"1P LADDER ", "2P VERSUS ",
                                        " TRAINING ", " SURVIVAL "};
  unsigned char i;
  if (bb_btnp(BB_UP | BB_DOWN)) {
    mode = (mode + (bb_btnp(BB_UP) ? MODES - 1 : 1)) % MODES;
    bb_sfx(SFX_HIT);
  }
  bb_ai_choice(12);
  fid[1] = rival();
  for (i = 0; i < MODES; ++i)
    bb_text(15, 14 + i * 2, names[i], mode == i ? BB_YELLOW : BB_WHITE);
  bb_text(15, 22, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
  title_fighters();
  if (!bb_btnp(BB_FIRE)) return;
  bb_player_one();
  continue_ease = train_done = 0;
  train_end_t = 0;
  enter_select();
}

/* The stick of player p, and what of it is new */
#define STICK(p)   ((p) ? bb_joy2_now : bb_joy1_now)
#define PRESSED(p) (STICK(p) & ~((p) ? bb_joy2_was : bb_joy1_was))

static void choose(unsigned char p) {
  unsigned char jp = PRESSED(p);
  if (p_confirm[p]) return;
  if (jp & BB_LEFT) fid[p] = beside(fid[p], ROSTER - 1);
  if (jp & BB_RIGHT) fid[p] = beside(fid[p], 1);
  if (jp & BB_FIRE) p_confirm[p] = 1;
}

static void step_select(void) {
  choose(0);
  if (mode == MODE_VS)
    choose(1);
  else
    fid[1] = rival();
  title_fighters();
  if (!p_confirm[0] || (mode == MODE_VS && !p_confirm[1])) return;
  if (fid[1] == fid[0]) fid[1] = beside(fid[1], 1); /* two cannot be the same */
  if (mode == MODE_SURVIVE && fid[0] == F_ZENITH)   /* he is met, not chosen */
    fid[0] = beside(F_ZENITH, 1);
  start_ladder();
  start_fight();
}

static void step_fight(void) {
  unsigned char p;
  gap = bb_abs(fx[0] - fx[1]) >> 4;
  for (p = 0; p < 2; ++p)
    if (fy[p] == FLOOR_SUB && fst[p] != ST_ATK) facing[p] = fx[p] > fx[p ^ 1];

  control_fighter(0, STICK(0), PRESSED(0));
  if (mode == MODE_VS)
    control_fighter(1, STICK(1), PRESSED(1));
  else
    ai_step();
  update_fighter(0);
  update_fighter(1);
  keep_apart();
  effects = 0;
  update_projectiles();
  update_fruit();

  if (mode == MODE_TRAIN) { /* no clock; the ladder follows the last lesson */
    if (train_done == 15 && ++train_end_t > 125) {
      mode = MODE_LADDER;
      start_ladder();
      start_fight();
    }
    return;
  }
  if (shout_t && !--shout_t) show_name();
  if (round_timer && --round_timer % 50 == 0) draw_hud();
  if (fhp[0] == 0 || fhp[1] == 0 || round_timer == 0) finish_round();
}

int main(void) {
  bb_init();
  make_mirrors();
  in_pose[0] = in_pose[1] = POSES; /* none yet */
  enter_title();

  for (;;) {
    bb_frame();
    if (mode != MODE_VS && (gstate == GS_FIGHT || gstate == GS_BOW) &&
        bb_btnp2(BB_FIRE)) {
      gstate = GS_CHALLENGER;
      gtimer = 100;
      say(W_CHALLENGER);
    }
    switch (gstate) {
    case GS_TITLE:
      step_title();
      break;
    case GS_SELECT:
      step_select();
      break;
    case GS_BOW:
      draw_fighters();
      if (gtimer == 35) say(W_FIGHT);
      if (waited()) {
        clear_sky(1);
        gstate = GS_FIGHT;
      }
      break;
    case GS_FIGHT:
      do step_fight();
      while (gstate == GS_FIGHT && bb_again());
      draw_fighters();
      break;
    case GS_ROUND_END:
      draw_fighters();
      if (waited()) next_round();
      break;
    case GS_BONUS:
      do {
        facing[0] = effects = 0;
        control_fighter(0, STICK(0), PRESSED(0));
        update_fighter(0);
        update_bonus();
      } while (gstate == GS_BONUS && bb_again());
      draw_fighters();
      if ((bb_frames & 15) == 0) draw_hud();
      break;
    case GS_CONTINUE:
      bb_num(19, 10, (gtimer + 49) / 50, 2, BB_WHITE);
      /* a press counts after 0.8 s: not one still meant for a punch */
      if (gtimer < CONT_TIME - 40 && bb_btnp1(BB_FIRE)) {
        points = 0;
        if (continue_ease < 3) ++continue_ease;
        start_fight();
      } else if (waited()) {
        game_over();
      }
      break;
    case GS_CHALLENGER:
      if (!waited()) break;
      mode = MODE_VS;
      enter_select();
      break;
    case GS_CHAMPION:
      draw_fighters();
      if (!shadow && !continue_ease) { /* one more to come */
        if (!waited()) break;
        shadow = 1;
        start_fight();
        break;
      }
      /* fall through */
    default: /* game over, champion */
      if (waited() && bb_btnp(BB_FIRE)) enter_title();
    }
  }
}
