/* Brawler - one-on-one martial arts fighter (1P ladder, 2P versus, training).
 * Implements blip-spec's brawler.spec. Made with breadbin Studio.
 *
 *   back        high guard         down+back   low guard
 *   fire        punch              down+fire   low kick / sweep
 *   up+fire     high kick / punch  motions     three fighter tricks!
 *   2P versus:  port 2 = P1, port 1 = P2 */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "poses.h"

/* The C64's joystick has one button; the rule tests press the kick too. */
#define BTN_PUNCH BB_FIRE
#define BTN_KICK  0x20

/* Positions are in 1/16 pixel, times in frames (50 a second). */
#define FLOOR_Y     126 /* a standing fighter's y in pixels */
#define FLOOR_SUB   (FLOOR_Y * 16)
#define STAGE_LEFT  (16 * 16)
#define STAGE_RIGHT (256 * 16)
#define STAGE_W     (STAGE_RIGHT - STAGE_LEFT)
#define THROW_DIST  326 /* 0.085 of the stage */
#define JUMP_GRAV   4

#define ROSTER      14
#define LADDER_LEN  13
#define ROUND_TIME  (45 * 50)
#define BOW_TIME    105
#define FRUIT_AT    (33 * 50) /* (left of the round) */
#define FRUIT_LIFE  (9 * 50)
#define BONUS_TIME  (20 * 50)
#define CONT_TIME   (9 * 50)
#define MAX_BARRELS 10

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

/* Home stages */
enum {
  STG_ISLAND,
  STG_DOCKS,
  STG_AIRBASE,
  STG_BATHHOUSE,
  STG_ROOFTOP,
  STG_VILLAGE,
  STG_FORTRESS,
  STG_TEMPLE,
  STG_STREET,
  STG_PAGODA,
  STG_COLOSSEUM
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

enum { MODE_LADDER, MODE_VS, MODE_TRAIN };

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
static const unsigned char atk_startup[ATTACKS] = {6, 4, 5, 9, 12, 8, 7, 4, 4,
                                                   5, 6, 7, 7, 9,  6, 6, 6};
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
  {"RYUKA ", BODY_GI, BB_WHITE, 100, 17, 80, 100, 100, 100, STG_ISLAND, {TRK_BOLT, TRK_RISE, TRK_COUNTER}, COMBO3(CB_P, CB_P, CB_K)},
  {"BRUTUS", BODY_BARE, BB_BROWN, 120, 13, 70, 128, 88, 100, STG_DOCKS, {TRK_CHARGE, TRK_GRAB, TRK_QUAKE}, COMBO3(CB_K, CB_P, CB_P)},
  {"KESTRL", BODY_SUIT, BB_CYAN, 108, 23, 89, 96, 112, 100, STG_AIRBASE, {TRK_LEAP, TRK_FLURRY, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
  {"GIOTTO", BODY_SUIT, BB_RED, 88, 31, 104, 100, 56, 50, STG_BATHHOUSE, {TRK_BOLT, TRK_BROTHERS, TRK_SLIDE}, COMBO3(CB_P, CB_K, CB_K)},
  {"WEBBER", BODY_SUIT, BB_LIGHTBLUE, 90, 43, 96, 92, 108, 100, STG_ROOFTOP, {TRK_BOLT, TRK_FLURRY, TRK_STEP}, COMBO3(CB_K, CB_P, CB_K)},
  {"GAMMA ", BODY_BARE, BB_LIGHTGREEN, 92, 12, 72, 145, 123, 150, STG_VILLAGE, {TRK_CHARGE, TRK_GRAB, TRK_QUAKE}, COMBO3(CB_P, CB_P, CB_P)},
  {"ZENITH", BODY_SUIT, BB_PURPLE, 200, 45, 80, 300, 100, 100, STG_FORTRESS, {TRK_LASER, TRK_QUAKE, TRK_STEP}, 0},
  {"JADE  ", BODY_GI, BB_GREEN, 96, 25, 94, 94, 114, 100, STG_TEMPLE, {TRK_LEAP, TRK_COUNTER, TRK_FLURRY}, COMBO3(CB_K, CB_P, CB_K)},
  {"REGENT", BODY_SUIT, BB_YELLOW, 106, 16, 77, 106, 102, 100, STG_AIRBASE, {TRK_CHARGE, TRK_GRAB, TRK_STEP}, COMBO3(CB_P, CB_P, CB_K)},
  {"KITE  ", BODY_SUIT, BB_CYAN, 98, 28, 93, 98, 112, 100, STG_AIRBASE, {TRK_LEAP, TRK_COUNTER, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_P)},
  {"AURELA", BODY_BARE, BB_ORANGE, 106, 12, 69, 108, 102, 108, STG_DOCKS, {TRK_CHARGE, TRK_COUNTER, TRK_QUAKE}, COMBO3(CB_P, CB_K, CB_P)},
  {"MACK  ", BODY_GI, BB_PINK, 108, 20, 82, 105, 100, 100, STG_STREET, {TRK_DRIVEBY, TRK_RISE, TRK_FLURRY}, COMBO3(CB_P, CB_P, CB_P)},
  {"DRAKE ", BODY_SUIT, BB_YELLOW, 110, 27, 91, 108, 106, 100, STG_PAGODA, {TRK_NUNCHAKU, TRK_ONEINCH, TRK_LEAP}, COMBO3(CB_P, CB_K, CB_K)},
  {"LANCER", BODY_GI, BB_CYAN, 112, 21, 87, 110, 108, 102, STG_COLOSSEUM, {TRK_LEAP, TRK_GRAB, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
};
/* clang-format on */

static const char stage_names[11][11] = {
  "THE ISLAND", "THE DOCKS ", " AIR BASE ", "BATH HOUSE",
  " ROOFTOP  ", "RIVER VLG ", " FORTRESS ", "  TEMPLE  ",
  "THE STREET", "  PAGODA  ", "COLOSSEUM "};

/* The sky's three colours from the top down, and the ground behind the fighters' feet */
static const unsigned char stage_sky[11][4] = {
  {BB_LIGHTBLUE, BB_LIGHTBLUE, BB_CYAN, BB_ORANGE}, /* island */
  {BB_PURPLE, BB_RED, BB_PINK,
   BB_ORANGE}, /* docks: dusk down to a coral horizon */
  {BB_BLUE, BB_LIGHTBLUE, BB_CYAN, BB_GREY},         /* air base */
  {BB_BROWN, BB_ORANGE, BB_PINK, BB_ORANGE},         /* bath house */
  {BB_BLACK, BB_BLUE, BB_PURPLE, BB_DARKGREY},       /* rooftop */
  {BB_LIGHTBLUE, BB_CYAN, BB_LIGHTGREEN, BB_ORANGE}, /* village */
  {BB_BLACK, BB_PURPLE, BB_LIGHTBLUE, BB_DARKGREY},  /* fortress */
  {BB_BLACK, BB_BLUE, BB_LIGHTBLUE, BB_GREY},        /* temple */
  {BB_PURPLE, BB_RED, BB_ORANGE, BB_DARKGREY},       /* street */
  {BB_RED, BB_ORANGE, BB_PINK, BB_ORANGE},           /* pagoda */
  {BB_BLUE, BB_PURPLE, BB_ORANGE, BB_ORANGE}         /* colosseum */
};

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
static unsigned long points;     /* player 1's */
static unsigned char continue_ease;
static unsigned char
  train_done; /* lessons: a bit for each trick and one for the combo */
static unsigned int train_end_t;
static unsigned char p_confirm[2];

/* The fighters: player 1, then player 2 or the computer */
static int fx[2], fy[2], fvx[2], fvy[2];
static unsigned char fid[2];
static unsigned int fhp[2];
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
static unsigned char stick_hist[2][16], stick_pos[2];

/* Bolts */
static int fbx[2], fbvx[2];
static unsigned char fbon[2], fb_web[2], fb_weak[2];

/* Giotto's brothers: called, still to come, frames until the next, running now, and how many have come */
static unsigned char bro_used[2], bro_left[2], bro_wait[2], bro_on[2],
  bro_came[2];
static int bro_x[2], bro_vx[2];

static unsigned char fruit_spawned, fruit_on;
static int fruit_x;
static unsigned int fruit_t;

/* The bonus round's barrels: 5 standing or 10 falling */
static unsigned char bonus_n, barrels_left, barrels_broken;
static unsigned char bar_st[MAX_BARRELS]; /* 1 = there, 2 = still to fall */
static unsigned char bar_hp[MAX_BARRELS];
static int bar_x[MAX_BARRELS], bar_y[MAX_BARRELS], bar_vy[MAX_BARRELS];
static unsigned char bar_drop_t;

static unsigned char ai_timer, ai_joy;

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

#define FWD(p)       (facing[p] ? BB_LEFT : BB_RIGHT)
#define BACK(p)      (facing[p] ? BB_RIGHT : BB_LEFT)
#define AHEAD(p, by) (facing[p] ? -(by) : (by))

static void keep_on_stage(unsigned char who) {
  unsigned char p = who;
  if (fx[p] < STAGE_LEFT) fx[p] = STAGE_LEFT;
  if (fx[p] > STAGE_RIGHT) fx[p] = STAGE_RIGHT;
}

static int reach_of(unsigned char p) { /* 44 pixels for Ryuka */
  return 176 * roster[fid[p]].reach_pct / 25;
}

static unsigned char kind_of(unsigned char p) {
  return atk_kind[fatk[p]] | trk_kind[fatk_kind[p]] |
         (fatk_weak[p] ? HIT_WEAK : 0) | (fatk_fin[p] ? HIT_KNOCK : 0);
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

static unsigned char ai_think_frames(unsigned char f_num) {
  int t = 26 - (f_num - 1) * 11 / 12 + continue_ease * 2;
  if (t < 10) t = 10;
  return t;
}

static unsigned char ai_guard_pct(unsigned char f_num) {
  int g = 22 + (f_num - 1) * 11 / 2 - continue_ease * 6;
  if (g < 10) g = 10;
  if (g > 95) g = 95;
  return g;
}

static void build_ladder(unsigned char player_id) {
  unsigned char i, k, n = 0, tmp;
  for (i = 0; i < ROSTER; ++i) {
    if (base_order[i] != player_id) ladder[n++] = base_order[i];
  }
  /* Ensure no two consecutive fights share the same home stage */
  for (i = 1; i < LADDER_LEN; ++i) {
    if (roster[ladder[i]].stage == roster[ladder[i - 1]].stage) {
      for (k = 0; k < LADDER_LEN - 2; ++k) {
        if (k == i || k == i - 1) continue;
        if (roster[ladder[k]].stage != roster[ladder[i - 1]].stage &&
            (i + 1 >= LADDER_LEN ||
             roster[ladder[k]].stage != roster[ladder[i + 1]].stage) &&
            (k == 0 ||
             roster[ladder[i]].stage != roster[ladder[k - 1]].stage) &&
            roster[ladder[i]].stage != roster[ladder[k + 1]].stage) {
          tmp = ladder[i];
          ladder[i] = ladder[k];
          ladder[k] = tmp;
          break;
        }
      }
    }
  }
}

/* ── The screen ── */

static void draw_bar(unsigned char x, unsigned char p) {
  unsigned char i, full = (unsigned long)fhp[p] * 14 / roster[fid[p]].hp;
  if (fhp[p] && full == 0) full = 1;
  for (i = 0; i < 14; ++i) { /* both empty towards the clock */
    if ((p ? 13 - i : i) < full)
      bb_set_tile_col(x + i, 1, TILE_HP, BB_YELLOW);
    else
      bb_set_tile_col(x + i, 1, TILE_HP_EMPTY, BB_RED);
  }
}

static void draw_digit(unsigned char x, unsigned char d) {
  bb_set_tile_col(x, 0, TILE_DIGIT + d * 2, BB_WHITE);
  bb_set_tile_col(x, 1, TILE_DIGIT + 1 + d * 2, BB_WHITE);
}

static void draw_won(unsigned char x, unsigned char won) {
  bb_set_tile_col(x, 2, won ? TILE_WON : TILE_TO_WIN,
                  won ? BB_YELLOW : BB_BLACK);
}

static void draw_hud(void) {
  unsigned char i, secs = round_timer / 50;
  draw_bar(3, 0);
  if (gstate != GS_BONUS) draw_bar(23, 1);
  draw_digit(19, secs / 10);
  draw_digit(20, secs % 10);
  bb_num32(5, 3, points, 5, BB_WHITE);
  for (i = 0; i < 2; ++i) {
    draw_won(16 - i, i < rounds_won);
    draw_won(23 + i, i < rounds_lost);
  }
}

/* A fighter's face at x, 0 and its name; the right one looks left, so its pixels go the other way round. */
static void draw_face(unsigned char p, unsigned char x) {
  unsigned char i, b, tile = TILE_FACE + p * 4;
  const unsigned char *from = faces[fid[p]];
  unsigned char *to = (unsigned char *)bb_tile_picture(tile);
  for (i = 0; i < 32; ++i) {
    b = from[p ? i ^ 8 : i];
    to[i] = p ? b << 6 | b >> 6 | (b & 0x0C) << 2 | (b & 0x30) >> 2 : b;
  }
  for (i = 0; i < 4; ++i)
    bb_set_tile_col(x + (i & 1), i >> 1, tile + i,
                    face_ink[fid[p]] | 8); /* (8: multicolour) */
  bb_text(p ? 31 : 3, 2, roster[fid[p]].name, BB_WHITE);
}

static void set_sky(unsigned char stg, unsigned char border) {
  const unsigned char *sky = stage_sky[stg];
  bb_split_mc(0, 0, BB_PURPLE, border, BB_BLACK, BB_PINK);
  bb_split_mc(1, 4, sky[0], border, BB_BLACK, sky[1]);
  bb_split_mc(2, 6, sky[1], border, BB_BLACK, sky[0]);
  bb_split_mc(3, 9, sky[2], border, BB_BLACK, BB_RED);
  bb_split_mc(4, 12, sky[2], border, BB_BLACK, BB_BROWN);
  bb_split_mc(5, 14, BB_RED, border, BB_BLACK, BB_PINK);
  bb_split_mc(6, 15, BB_BLUE, border, BB_BLACK, BB_PINK);
  bb_split_mc(7, 17, BB_BROWN, border, BB_BLACK, BB_PINK);
  bb_split_mc(8, 19, sky[3], border, BB_BLACK, BB_BROWN);
  bb_split_mc(9, 22, BB_BROWN, border, BB_BLACK, BB_ORANGE);
}

static void show_room(unsigned char room, unsigned char stg) {
  bb_spr_all_hide();
  bb_room(room);
  set_sky(stg, BB_BLACK);
  bb_splits_on(10);
}

static void setup_stage(unsigned char stg) {
  show_room(ROOM_ARENA, stg);
  bb_set_tile_col(3, 3, TILE_COIN, BB_YELLOW);
  draw_face(0, 1);
  if (gstate == GS_BONUS) {
    bb_text(17, 3, "BONUS!", BB_YELLOW);
  } else {
    draw_face(1, 37);
    bb_text(15, 3, stage_names[stg], BB_WHITE);
  }
  draw_hud();
}

/* ── Rounds ── */

/* What is 0 for both fighters when a round starts */
static unsigned char *const fresh[] = {
  fst,        ftimer,       fatk,       fatk_kind,  fatk_age,  fatk_weak,
  fatk_fin,   fbase_dmg,    fhit,       fhit_clean, fflurry_n, air_jkick,
  buf_atk,    blows_landed, last_trick, run_len,    run_seq,   combo_hits,
  recent_dec, been_dizzy,   web_hits,   fbon,       bro_used,  bro_left,
  bro_wait,   bro_on,       bro_came};

static void place_fighters(int x0, int x1) {
  unsigned char i;
  for (i = 0; i < sizeof fresh / sizeof *fresh; ++i)
    fresh[i][0] = fresh[i][1] = 0;
  memset(timers, 0, sizeof timers);
  memset(stick_hist, 0, sizeof stick_hist);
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

static void start_round(void) {
  unsigned char stg = roster[fid[1]].stage;
  place_fighters(STAGE_LEFT + 768, STAGE_RIGHT - 768);
  round_timer = ROUND_TIME;
  first_blow = fruit_spawned = fruit_on = 0;
  ai_joy = 0;
  ai_timer = ai_think_frames(bout + 1);
  gstate = GS_BOW;
  gtimer = BOW_TIME;
  setup_stage(stg);
  bb_music(stg % 3);
}

static void start_fight(void) {
  rounds_won = rounds_lost = 0;
  if (mode == MODE_LADDER)
    fid[1] = ladder[bout];
  else if (mode == MODE_TRAIN)
    fid[1] = rival();
  start_round();
}

static void start_ladder(void) {
  points = 0;
  bout = 0;
  build_ladder(fid[0]);
}

static void start_bonus(unsigned char n) {
  unsigned char i;
  bonus_n = barrels_left = n;
  barrels_broken = 0;
  round_timer = BONUS_TIME;
  place_fighters(STAGE_LEFT + 320, STAGE_RIGHT + 1000);
  for (i = 0; i < n; ++i) {
    if (n == 5) {
      bar_st[i] = 1;
      bar_hp[i] = 6; /* 3 light blows or 2 heavy ones */
      bar_x[i] = STAGE_LEFT + 1100 + i * 480;
      bar_y[i] = FLOOR_SUB + 256;
    } else {
      bar_st[i] = 2;
      bar_hp[i] = 1;
    }
  }
  bar_drop_t = 25;
  gstate = GS_BONUS;
  setup_stage(STG_DOCKS);
}

/* ── Hits ── */

static void apply_knockback(unsigned char atk, unsigned char def, int by) {
  int x;
  by = AHEAD(atk, by);
  x = fx[def] += by;
  keep_on_stage(def);
  if (fx[def] != x) { /* against the wall: the attacker is pushed back */
    fx[atk] -= by;
    keep_on_stage(atk);
  }
}

static void lose(unsigned char atk, unsigned char def, unsigned int dmg) {
  fhp[def] = fhp[def] > dmg ? fhp[def] - dmg : 0;
  if (atk == 0) points += dmg * 10;
}

/* A blow of a kind (HIT_) reaches def. Returns 1 if it lands. */
static unsigned char deal_hit(unsigned char atk, unsigned char def,
                              unsigned char base, unsigned char kind) {
  unsigned int dmg;
  unsigned long strong = (unsigned long)base * roster[fid[atk]].str_pct;

  if (invuln_t[def] || fst[def] == ST_DOWN) return 0;

  if (!(kind & (HIT_SURE | HIT_LASER))) {
    if (fst[def] == ST_COUNTER) { /* turns the blow and floors the attacker */
      fst[def] = fst[atk] = ST_IDLE;
      ftimer[def] = 0;
      deal_hit(def, atk, 16,
               HIT_KNOCK | HIT_TRICK | HIT_SURE | HIT_HEAVY |
                 (fatk_weak[def] ? HIT_WEAK : 0));
      return 0;
    }
    if (parry_t[def]) { /* turns it aside, and the attacker is open */
      parry_t[def] = 0;
      fst[atk] = ST_STUN;
      ftimer[atk] = 25;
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

  if (kind & HIT_LASER) {
    dmg = fid[def] == F_DRAKE ? 19 : fhp[def]; /* only Drake lives through it */
  } else {
    if (fid[atk] == F_DRAKE && fid[def] == F_ZENITH) dmg = strong * 5 / 200;
    if (fst[def] == ST_ATK) /* a counter-hit */
      dmg = fid[atk] == F_DRAKE ? (strong * 3 + 100) / 200 : dmg * 5 / 4;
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
    if (!first_blow) points += 500;
    if (fatk_fin[0]) points += 1000;
    fatk_fin[0] = 0;
  }
  first_blow = 1;
  if (mode == MODE_TRAIN && def == 1 && fhp[1] < 20) fhp[1] = roster[fid[1]].hp;

  ++combo_hits[def];
  recent_dmg[def] += dmg;
  if (web_t[def] && ++web_hits[def] >= 2) web_t[def] = web_hits[def] = 0;

  if (kind & HIT_KNOCK) {
    fst[def] = ST_DOWN;
    ftimer[def] = 50;
    invuln_t[def] = 52;
    if (fatk[atk] == ATK_THROW) throw_cd[def] = 125;
  } else {
    if (kind & HIT_HEAVY) stagger_t[def] = 75;
    if (!been_dizzy[def] && recent_dmg[def] >= 50) {
      been_dizzy[def] = 1;
      fst[def] = ST_DIZZY;
      ftimer[def] = 75;
    } else {
      fst[def] = ST_HURT;
      ftimer[def] = 14;
    }
  }
  apply_knockback(atk, def,
                  kind & HIT_KNOCK               ? 192
                  : fatk_kind[atk] == TRK_FLURRY ? 16
                  : kind & HIT_HEAVY             ? 96
                                                 : 48);

  spark_x = (fx[def] >> 4) + 24;
  spark_y = (fy[def] >> 4) + 6;
  spark_t = 8;
  flash_t = fhp[def] ? 2 : 6;
  draw_hud();
  return 1;
}

/* ── The stick and the attacks ── */

static void record_stick(unsigned char p, unsigned char joy) {
  stick_pos[p] = (stick_pos[p] + 1) & 15;
  stick_hist[p][stick_pos[p]] =
    (joy & BB_DOWN ? 1 : 0) | (joy & FWD(p) ? 2 : 0) | (joy & BACK(p) ? 4 : 0);
}

/* Whether the stick has lately been at a, then b, then c (0: no third). */
static unsigned char has_motion(unsigned char p, unsigned char a,
                                unsigned char b, unsigned char c) {
  unsigned char i, want = a;
  for (i = 1; i <= 16; ++i) {
    if (!(stick_hist[p][(stick_pos[p] + i) & 15] & want)) continue;
    if (want == a) {
      want = b;
    } else if (want == b && c) {
      want = c;
    } else {
      return 1;
    }
  }
  return 0;
}

static void start_trick(unsigned char p, unsigned char slot) {
  unsigned char opp = p ^ 1, trk = roster[fid[p]].trick[slot];
  fatk_kind[p] = trk;
  last_trick[p] = slot + 1;
  if (trick_cd[p]) fatk_weak[p] = 1;
  trick_cd[p] = 100;
  if (mode == MODE_TRAIN && p == 0) train_done |= 1 << slot;
  bb_sfx(SFX_SPEC);
  fbase_dmg[p] = trk_dmg[trk];
  ftimer[p] = trk_time[trk];

  switch (trk) {
  case TRK_COUNTER:
    fst[p] = ST_COUNTER;
    break;
  case TRK_STEP: /* behind the opponent's back */
    fx[p] = fx[opp] + (fx[p] <= fx[opp] ? 384 : -384);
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
    fvx[p] = AHEAD(p, 56);
  }
}

static void start_attack(unsigned char p, unsigned char atk,
                         unsigned char weak) {
  unsigned char opp = p ^ 1;

  fatk[p] = atk;
  fatk_weak[p] = weak;
  fatk_kind[p] = TRK_NONE;
  fatk_fin[p] = fatk_age[p] = fhit[p] = fhit_clean[p] = fflurry_n[p] = 0;
  fst[p] = ST_ATK;

  if (atk >= ATK_TRICK1) {
    start_trick(p, atk - ATK_TRICK1);
    return;
  }

  if (atk == ATK_LPUNCH && fy[p] == FLOOR_SUB && fy[opp] == FLOOR_SUB &&
      throw_cd[opp] == 0 && gstate == GS_FIGHT &&
      bb_abs(fx[p] - fx[opp]) <= THROW_DIST)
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
    fvx[p] = AHEAD(p, 64);
    fvy[p] = -36;
  }

  fatk[p] = atk;
  fbase_dmg[p] = atk_dmg[atk];
  ftimer[p] = atk_startup[atk] + 2 + atk_recovery[atk];
}

static unsigned char pick_attack(unsigned char p, unsigned char joy,
                                 unsigned char jp) {
  unsigned char kick = jp & BTN_KICK, fwd = joy & FWD(p);
  if (!(jp & (BTN_PUNCH | BTN_KICK))) return ATK_NONE;

  if ((joy & (BTN_PUNCH | BTN_KICK)) == (BTN_PUNCH | BTN_KICK))
    return ATK_TRICK1; /* (a weak one) */
  if (fy[p] < FLOOR_SUB) return kick ? ATK_JKICK : ATK_JPUNCH;

  if (!kick && has_motion(p, 1, 2, 0)) return ATK_TRICK1;
  if (has_motion(p, 4, 1, 2)) return ATK_TRICK3;
  if (has_motion(p, 1, 4, 0)) return ATK_TRICK2;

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
  int spd;

  record_stick(p, joy);
  if (web_t[p]) return;
  weak = (joy & (BTN_PUNCH | BTN_KICK)) == (BTN_PUNCH | BTN_KICK);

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
      fst[p] = ST_IDLE;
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

  if (jp & fwd && !(joy & (BB_UP | BB_DOWN | BTN_PUNCH | BTN_KICK)) &&
      fy[p] == FLOOR_SUB)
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
  if (joy & back) {
    fst[p] = joy & BB_DOWN ? ST_LGUARD : ST_GUARD;
    if (!(joy & BB_DOWN) && fst[p ^ 1] != ST_ATK) {
      spd = (spd * 3 + 2) / 4;
      fx[p] -= AHEAD(p, spd);
    }
  } else if (joy & BB_DOWN) {
    fst[p] = ST_CROUCH;
  } else if (joy & fwd) {
    fx[p] += AHEAD(p, spd);
  }

  if (jp & BB_UP) {
    fvy[p] = -(int)roster[fid[p]].jump_v0;
    fvx[p] = joy & fwd ? AHEAD(p, spd) : joy & back ? -AHEAD(p, spd) : 0;
  }
}

static void ai_step(void) {
  unsigned char jp = 0, r, f_num = bout + 1;

  if (mode == MODE_TRAIN) {
    ai_joy = 0;
  } else if (ai_timer) {
    --ai_timer;
  } else {
    ai_timer = ai_think_frames(f_num);
    ai_joy = 0;
    r = bb_rnd();
    if (fst[0] == ST_ATK && bb_rnd() % 100 < ai_guard_pct(f_num)) {
      ai_joy = BACK(1) | (kind_of(0) & HIT_LOW ? BB_DOWN : 0);
    } else if (bb_abs(fx[1] - fx[0]) > 640) {
      ai_joy = FWD(1);
      if ((r & 15) == 0) jp = BTN_PUNCH;
    } else if (r < 60 + f_num * 6) {
      jp = r & 1 ? BTN_PUNCH : BTN_KICK;
      ai_joy = r & 2 ? BB_UP : r & 4 ? BB_DOWN : 0;
    } else {
      ai_joy = r < 140 ? BACK(1) : FWD(1);
    }
  }
  control_fighter(1, ai_joy, jp);
}

/* ── What moves ── */

static void hit_barrels(unsigned char p) {
  unsigned char i, dmg = kind_of(p) & (HIT_HEAVY | HIT_TRICK) ? 3 : 2;
  int ax = fx[p] + AHEAD(p, reach_of(p));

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
    points += 1000;
    if (++barrels_broken == bonus_n) points += 3000 + round_timer / 50 * 100;
    return;
  }
}

static void strike(unsigned char who) {
  unsigned char p = who, opp = p ^ 1, trk = fatk_kind[p],
                age = fatk_age[p] - atk_startup[fatk[p]], kind;
  int reach;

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
    fbx[p] = fx[p] + (facing[p] ? -192 : 320);
    fbvx[p] = AHEAD(p, 80);
    return;
  }
  if (kind & HIT_LONG) reach += 256;
  if (trk == TRK_QUAKE) { /* this and the laser are felt all over the stage */
    fhit[p] = 1;
    if (fy[opp] != FLOOR_SUB) return;
  } else if (trk != TRK_LASER) {
    if (bb_abs(fx[p] - fx[opp]) > reach ||
        (fatk[p] == ATK_LPUNCH && fy[opp] < FLOOR_SUB - 160))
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
    fvy[p] += JUMP_GRAV;
    if (fy[p] >= FLOOR_SUB) {
      fy[p] = FLOOR_SUB;
      fvy[p] = fvx[p] = 0;
      if (fid[p] == F_GAMMA && air_jkick[p] && gstate == GS_FIGHT &&
          fy[opp] == FLOOR_SUB)
        deal_hit(p, opp, 4,
                 HIT_LOW | HIT_KNOCK | HIT_SURE |
                   HIT_HEAVY); /* the floor shakes */
      air_jkick[p] = 0;
      if (fst[p] == ST_ATK && fatk[p] >= ATK_JPUNCH && fatk[p] <= ATK_FLYKICK) {
        fst[p] = ST_IDLE;
        ftimer[p] = 0;
      }
    }
  }
  keep_on_stage(p);
  if (fst[p] == ST_ATK) strike(p);
}

static void update_projectiles(void) {
  unsigned char p, opp;

  if (fbon[0] && fbon[1] && bb_abs(fbx[0] - fbx[1]) < 256) {
    fbon[0] = fbon[1] = 0;
    bb_sfx(SFX_BLOCK);
  }

  for (p = 0; p < 2; ++p) {
    opp = p ^ 1;
    if (fbon[p]) {
      fbx[p] += fbvx[p];
      if (fbx[p] < STAGE_LEFT - 256 || fbx[p] > STAGE_RIGHT + 256) fbon[p] = 0;
      /* (its two pictures' mirror images are in between) */
      effect(SPR_FIREBALL + (bb_frames >> 1 & 2) + (fbvx[p] < 0),
             (fbx[p] >> 4) + 24, FLOOR_Y - 8, fb_web[p] ? BB_WHITE : BB_YELLOW);
      if (bb_abs(fbx[p] - fx[opp]) < 320 && fy[opp] > FLOOR_SUB - 320) {
        fbon[p] = 0;
        if (deal_hit(p, opp, 16,
                     fb_weak[p] ? HIT_TRICK | HIT_WEAK : HIT_TRICK) &&
            fb_web[p]) {
          web_t[opp] = 250;
          web_hits[opp] = 0;
        }
      }
    }

    if (bro_left[p]) {
      if (bro_wait[p]) {
        --bro_wait[p];
      } else if (!bro_on[p]) {
        --bro_left[p];
        bro_on[p] = 1;
        bro_x[p] = facing[p] ? STAGE_RIGHT : STAGE_LEFT;
        bro_vx[p] = AHEAD(p, 112);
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
  unsigned char p, full;
  if (!fruit_spawned && round_timer && round_timer <= FRUIT_AT) {
    fruit_spawned = fruit_on = 1;
    fruit_x = STAGE_LEFT + STAGE_W / 2;
    fruit_t = FRUIT_LIFE;
  }
  if (!fruit_on) return;
  if (--fruit_t == 0) fruit_on = 0;
  effect(SPR_APPLE, (fruit_x >> 4) + 24, FLOOR_Y + 14, BB_GREEN);
  for (p = 0; p < 2; ++p) {
    if (bb_abs(fx[p] - fruit_x) >= 128 || fy[p] != FLOOR_SUB) continue;
    full = roster[fid[p]].hp;
    fhp[p] += full / 8;
    if (fhp[p] > full) fhp[p] = full;
    if (p == 0) points += 100;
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

static unsigned char
  mirror[2][256]; /* each byte with its pixels in reverse: hires, multicolour */

static void make_mirrors(void) {
  unsigned char i = 0, k;
  do {
    for (k = 0; k < 8; ++k)
      if (i & 1 << k) {
        mirror[0][i] |= 128 >> k;
        mirror[1][i] |= k & 1 ? 256 >> k : 64 >> k;
      }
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
  if (fhp[p] == 0) return POSE_DOWN;
  if (fst[p] == ST_ATK)
    return fatk_age[p] >= 3 ? pose
           : WIDE(pose)     ? POSE_CROUCH
                            : POSE_GUARD; /* it draws back first */
  if (fst[p] != ST_IDLE) return of_state[fst[p]];
  if (gstate == GS_ROUND_END && fhp[p] > fhp[p ^ 1])
    return bb_frames & 16 ? POSE_UPPER : POSE_STAND; /* cheers */
  if (fy[p] != FLOOR_SUB) return POSE_JUMP;
  return moved && x & 128 ? POSE_WALK : POSE_STAND;
}

/* Get a pose into a fighter's other four images, half of it a frame, and then show those. Returns 0 if it has it. */
static unsigned char take_pose(unsigned char who, unsigned char pose,
                               unsigned char left) {
  unsigned char p = who, k = half[p], img, turn, big;
  const FighterDef *f = &roster[fid[p]];
  const unsigned char *from;
  if (k == 0) {
    if (pose == in_pose[p] && left == in_left[p] && fid[p] == in_id[p])
      return 0;
    new_pose[p] = pose;
    new_left[p] = left;
  }
  turn = new_left[p];
  img = SPR_P1_OVER + p * 8 + (bank[p] ^ 4) + k;
  from = poses[f->body * POSES + new_pose[p]] + k * 63;
  if (turn && WIDE(new_pose[p])) ++img;
  bb_spr_load(img, from, turn ? mirror[k >> 1] : 0, k ? f->col : BB_BLACK);
  bb_spr_load(img ^ 1, from + 63, turn ? mirror[k >> 1] : 0,
              k ? f->col : BB_BLACK);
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
                   img = SPR_P1_OVER + p * 8 + bank[p];
  const FighterDef *f = &roster[fid[p]];
  unsigned char big = f->size_pct > 75, w = big ? 48 : 24, h = big ? 42 : 21;
  int dx = pose_dx[f->body][in_pose[p]], x = (fx[p] >> 4) + 24,
      y = (fy[p] >> 4) + 36;
  if (!big) dx >>= 1;
  if (in_left[p]) dx = -dx;
  x += dx - (wide ? w : w >> 1);
  y -= wide ? h : h << 1;
  if (in_pose[p] == POSE_STAND && (bb_frames + slot * 8) & 32)
    ++y; /* breathes */
  for (k = 1; k < 3; ++k) {
    if (outline & k) {
      if (!big) bb_spr_size(slot, 0, 0); /* (effects are big) */
      bb_spr(slot, img, x, y);
    }
    slot += 4;
    img += 2;
    bb_spr(slot, img, x, y);
    slot -= 3;
    --img;
    if (wide)
      x += w;
    else
      y += h;
  }
}

static void draw_fighters(void) {
  static const unsigned char lent[2][4] = {
    {3, 1, 2, 0}, {2, 3, 6, 7}}; /* to effects; the second in the bonus round */
  const unsigned char *slots = lent[gstate == GS_BONUS];
  unsigned char p, i, s, taken = 0, loaded = 0;

  if (spark_t) {
    --spark_t;
    effect(spark_t & 2 ? SPR_STAR : SPR_STAR_2, spark_x, spark_y,
           spark_t & 2 ? BB_YELLOW : BB_WHITE);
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

static void finish_round(void) {
  bb_sfx(SFX_KO);
  if (fhp[0] >= fhp[1]) ++rounds_won;
  if (fhp[1] >= fhp[0]) ++rounds_lost;
  if (fhp[0] > fhp[1]) {
    points += 2000 + round_timer / 50 * 100;
    points += fhp[0] == roster[fid[0]].hp       ? 7000
              : fhp[0] * 2 >= roster[fid[0]].hp ? 1500
                                                : 500;
    bb_text(13, 10, "PLAYER 1 WINS!", BB_YELLOW);
  } else if (fhp[1] > fhp[0]) {
    bb_text(13, 10, mode == MODE_VS ? "PLAYER 2 WINS!" : "   YOU LOSE   ",
            BB_WHITE);
  } else {
    bb_text(15, 10, "   DRAW!  ", BB_CYAN);
  }
  draw_hud();
  gstate = GS_ROUND_END;
  gtimer = 75;
}

static void next_round(void) {
  if (rounds_won < 2 && rounds_lost < 2) {
    start_round();
  } else if (mode == MODE_VS) {
    gstate = GS_GAMEOVER;
  } else if (rounds_won < rounds_lost) {
    gstate = GS_CONTINUE;
    gtimer = CONT_TIME;
    bb_text(12, 10, "CONTINUE? FIRE!", BB_YELLOW);
  } else if (bout + 1 == LADDER_LEN) {
    gstate = GS_CHAMPION;
    bb_text(12, 12, "LADDER CHAMPION!", BB_YELLOW);
  } else if (bout == 2) {
    start_bonus(5);
  } else if (bout == 5) {
    start_bonus(10);
  } else {
    ++bout;
    start_fight();
  }
}

/* ── Title and choice of fighters ── */

static void enter_title(void) {
  show_room(ROOM_TITLE, STG_DOCKS);
  bb_music(SONG_FIGHT);
  gstate = GS_TITLE;
}

static void enter_select(void) {
  show_room(ROOM_TITLE, STG_DOCKS);
  bb_text(13, 15, "CHOOSE FIGHTER", BB_YELLOW);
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
  static const char names[3][11] = {"1P LADDER ", "2P VERSUS ", " TRAINING "};
  unsigned char i;
  if (bb_btnp(BB_UP | BB_DOWN)) {
    mode = (mode + (bb_btnp(BB_UP) ? 2 : 1)) % 3;
    bb_sfx(SFX_HIT);
  }
  if (bb_btnp(BB_LEFT | BB_RIGHT)) {
    fid[0] = beside(fid[0], bb_btnp(BB_LEFT) ? ROSTER - 1 : 1);
    bb_sfx(SFX_BLOCK);
  }
  fid[1] = rival();
  for (i = 0; i < 3; ++i)
    bb_text(15, 14 + i * 2, names[i], mode == i ? BB_YELLOW : BB_WHITE);
  bb_text(15, 22, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
  title_fighters();
  if (!bb_btnp(BB_FIRE)) return;
  continue_ease = train_done = 0;
  train_end_t = 0;
  start_ladder();
  if (mode == MODE_VS)
    enter_select();
  else
    start_fight();
}

static void choose(unsigned char p, unsigned char jp) {
  if (p_confirm[p]) return;
  if (jp & BB_LEFT) fid[p] = beside(fid[p], ROSTER - 1);
  if (jp & BB_RIGHT) fid[p] = beside(fid[p], 1);
  if (jp & BB_FIRE) p_confirm[p] = 1;
}

static void step_select(void) {
  choose(0, bb_joy1_now & ~bb_joy1_was);
  choose(1, bb_joy2_now & ~bb_joy2_was);
  title_fighters();
  if (!p_confirm[0] || !p_confirm[1]) return;
  if (fid[1] == fid[0]) fid[1] = beside(fid[1], 1); /* two cannot be the same */
  start_fight();
}

static void step_fight(void) {
  unsigned char p;
  for (p = 0; p < 2; ++p)
    if (fy[p] == FLOOR_SUB && fst[p] != ST_ATK) facing[p] = fx[p] > fx[p ^ 1];

  control_fighter(0, bb_joy1_now, bb_joy1_now & ~bb_joy1_was);
  if (mode == MODE_VS)
    control_fighter(1, bb_joy2_now, bb_joy2_now & ~bb_joy2_was);
  else
    ai_step();
  update_fighter(0);
  update_fighter(1);
  update_projectiles();
  update_fruit();
  draw_fighters();

  if (mode == MODE_TRAIN) { /* no clock; the ladder follows the last lesson */
    if (train_done == 15 && ++train_end_t > 125) {
      mode = MODE_LADDER;
      start_ladder();
      start_fight();
    }
    return;
  }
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
      bb_text(12, 10, "NEW CHALLENGER!", BB_YELLOW);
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
      if (waited()) gstate = GS_FIGHT;
      break;
    case GS_FIGHT:
      step_fight();
      break;
    case GS_ROUND_END:
      draw_fighters();
      if (waited()) next_round();
      break;
    case GS_BONUS:
      facing[0] = 0;
      control_fighter(0, bb_joy1_now, bb_joy1_now & ~bb_joy1_was);
      update_fighter(0);
      update_bonus();
      draw_fighters();
      if ((bb_frames & 15) == 0) draw_hud();
      break;
    case GS_CONTINUE:
      bb_num(19, 12, (gtimer + 49) / 50, 2, BB_WHITE);
      if (bb_btnp1(BB_FIRE)) {
        points = 0;
        ++continue_ease;
        start_fight();
      } else if (waited()) {
        gstate = GS_GAMEOVER;
        bb_text(14, 12, " GAME OVER ", BB_WHITE);
      }
      break;
    case GS_CHALLENGER:
      if (!waited()) break;
      mode = MODE_VS;
      enter_select();
      break;
    default: /* game over, champion */
      if (bb_btnp(BB_FIRE)) enter_title();
    }
  }
}
