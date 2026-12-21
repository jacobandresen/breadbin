/* Brawler - one-on-one martial arts fighter (1P ladder, 2P versus, training).
 * Implements blip-spec's brawler.spec. Made with breadbin Studio.
 *
 *   back        high guard         down+back   low guard
 *   fire        punch              down+fire   low kick / sweep
 *   up+fire     high kick / punch  motions     three fighter tricks!
 *   2P versus:  port 2 = P1, port 1 = P2
 *
 * Uses VIC-II hardware double-width & double-height sprites (bb_spr_size)
 * for 48x42 arcade fighters at a full 50 fps! */

#include "bb.h"
#include "assets.h"

/* Extra button bit for 2-button pads / rule runner (C64 1-button joystick uses BB_FIRE). */
#define BTN_PUNCH   BB_FIRE
#define BTN_KICK    0x20

#define SLOT_P1_HI  0
#define SLOT_P2_HI  1
#define SLOT_FB1    2
#define SLOT_FB2    3
#define SLOT_SPARK  4
#define SLOT_P1     5
#define SLOT_P2     6
#define SLOT_EXTRA  7

#define FLOOR_Y     126 /* top of 42px double-height fighter (pixels) */
#define FLOOR_SUB   (FLOOR_Y * 16)
#define STAGE_LEFT  (16 * 16)                  /* 256 subpx = 16 px */
#define STAGE_RIGHT (256 * 16)                 /* 4096 subpx = 256 px */
#define STAGE_W     (STAGE_RIGHT - STAGE_LEFT) /* 3840 subpx = 240 px */
#define THROW_DIST  326                        /* 0.085 of stage width */
#define BASE_REACH  (44 * 16)                  /* Ryuka melee reach in subpx */
#define JUMP_GRAV   4 /* subpx/frame^2 -> Ryuka v0=80 -> 40 frames (0.8s) */

#define ROSTER      14
#define LADDER_LEN  13
#define ROUND_SECS  45
#define ROUND_TIME  (ROUND_SECS * 50)
#define BOW_FRAMES  105       /* 2.1s round-start bow */
#define FRUIT_AT    (33 * 50) /* spawns at 33s left */
#define FRUIT_LIFE  (9 * 50)  /* lasts 9s */
#define BONUS_TIME  (20 * 50) /* 20s barrel bonus */
#define CONT_TIME   (9 * 50)  /* 9s continue countdown */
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
  TRK_ONEINCH
};

/* Game modes */
enum { MODE_LADDER, MODE_VS, MODE_TRAIN };

/* High-level game states */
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
  ATK_TRICK3
};

/* Combo button codes (2 bits each, packed into 1 byte: b0 | b1<<2 | b2<<4) */
#define CB_P            1
#define CB_K            2
#define COMBO3(a, b, c) ((unsigned char)((a) | ((b) << 2) | ((c) << 4)))

typedef struct {
  const char *name;
  unsigned char col;
  unsigned char hp;
  unsigned char walk_spd;  /* subpx/frame forward */
  unsigned char jump_v0;   /* initial upward speed (subpx/frame) */
  unsigned int str_pct;    /* 100 = 1.00 */
  unsigned char reach_pct; /* 100 = 1.00 */
  unsigned char size_pct;  /* 100 = 1.00 */
  unsigned char stage;
  unsigned char trick[3];
  unsigned char combo; /* 0 = none */
} FighterDef;

static const FighterDef roster[ROSTER] = {
  {"RYUKA ",
   BB_WHITE,
   100,
   17,
   80,
   100,
   100,
   100,
   STG_ISLAND,
   {TRK_BOLT, TRK_RISE, TRK_COUNTER},
   COMBO3(CB_P, CB_P, CB_K)},
  {"BRUTUS",
   BB_ORANGE,
   120,
   13,
   70,
   128,
   88,
   100,
   STG_DOCKS,
   {TRK_CHARGE, TRK_GRAB, TRK_QUAKE},
   COMBO3(CB_K, CB_P, CB_P)},
  {"KESTRL",
   BB_CYAN,
   108,
   23,
   89,
   96,
   112,
   100,
   STG_AIRBASE,
   {TRK_LEAP, TRK_FLURRY, TRK_SLIDE},
   COMBO3(CB_K, CB_K, CB_K)},
  {"GIOTTO",
   BB_RED,
   88,
   31,
   104,
   100,
   56,
   50,
   STG_BATHHOUSE,
   {TRK_BOLT, TRK_BROTHERS, TRK_SLIDE},
   COMBO3(CB_P, CB_K, CB_K)},
  {"WEBBER",
   BB_LIGHTBLUE,
   90,
   43,
   96,
   92,
   108,
   100,
   STG_ROOFTOP,
   {TRK_BOLT, TRK_FLURRY, TRK_STEP},
   COMBO3(CB_K, CB_P, CB_K)},
  {"GAMMA ",
   BB_LIGHTGREEN,
   92,
   12,
   72,
   145,
   123,
   150,
   STG_VILLAGE,
   {TRK_CHARGE, TRK_GRAB, TRK_QUAKE},
   COMBO3(CB_P, CB_P, CB_P)},
  {"ZENITH",
   BB_PURPLE,
   200,
   45,
   80,
   300,
   100,
   100,
   STG_FORTRESS,
   {TRK_LASER, TRK_QUAKE, TRK_STEP},
   0},
  {"JADE  ",
   BB_GREEN,
   96,
   25,
   94,
   94,
   114,
   100,
   STG_TEMPLE,
   {TRK_LEAP, TRK_COUNTER, TRK_FLURRY},
   COMBO3(CB_K, CB_P, CB_K)},
  {"REGENT",
   BB_YELLOW,
   106,
   16,
   77,
   106,
   102,
   100,
   STG_AIRBASE,
   {TRK_CHARGE, TRK_GRAB, TRK_STEP},
   COMBO3(CB_P, CB_P, CB_K)},
  {"KITE  ",
   BB_LIGHTGREY,
   98,
   28,
   93,
   98,
   112,
   100,
   STG_AIRBASE,
   {TRK_LEAP, TRK_COUNTER, TRK_SLIDE},
   COMBO3(CB_K, CB_K, CB_P)},
  {"AURELA",
   BB_BROWN,
   106,
   12,
   69,
   108,
   102,
   108,
   STG_DOCKS,
   {TRK_CHARGE, TRK_COUNTER, TRK_QUAKE},
   COMBO3(CB_P, CB_K, CB_P)},
  {"MACK  ",
   BB_PINK,
   108,
   20,
   82,
   105,
   100,
   100,
   STG_STREET,
   {TRK_DRIVEBY, TRK_RISE, TRK_FLURRY},
   COMBO3(CB_P, CB_P, CB_P)},
  {"DRAKE ",
   BB_YELLOW,
   110,
   27,
   91,
   108,
   106,
   100,
   STG_PAGODA,
   {TRK_NUNCHAKU, TRK_ONEINCH, TRK_LEAP},
   COMBO3(CB_P, CB_K, CB_K)},
  {"LANCER",
   BB_CYAN,
   112,
   21,
   87,
   110,
   108,
   102,
   STG_COLOSSEUM,
   {TRK_LEAP, TRK_GRAB, TRK_SLIDE},
   COMBO3(CB_K, CB_K, CB_K)}};

static const char *const stage_names[11] = {
  "THE ISLAND", "THE DOCKS ", " AIR BASE ", "BATH HOUSE",
  " ROOFTOP  ", "RIVER VLG ", " FORTRESS ", "  TEMPLE  ",
  "THE STREET", "  PAGODA  ", "COLOSSEUM "};

static const unsigned char stage_sky[11][3] = {
  {BB_BLUE, BB_LIGHTBLUE, BB_CYAN}, /* island */
  {BB_RED, BB_PINK, BB_PINK}, /* docks: warm sunset crimson -> coral horizon */
  {BB_BLUE, BB_CYAN, BB_LIGHTGREY},     /* air base */
  {BB_BROWN, BB_ORANGE, BB_YELLOW},     /* bath house */
  {BB_BLACK, BB_BLUE, BB_PURPLE},       /* rooftop */
  {BB_GREEN, BB_LIGHTGREEN, BB_YELLOW}, /* village */
  {BB_BLACK, BB_PURPLE, BB_LIGHTBLUE},  /* fortress */
  {BB_BLACK, BB_BLUE, BB_CYAN},         /* temple */
  {BB_DARKGREY, BB_RED, BB_ORANGE},     /* street */
  {BB_RED, BB_ORANGE, BB_YELLOW},       /* pagoda */
  {BB_BLUE, BB_ORANGE, BB_YELLOW}       /* colosseum */
};

/* Base ladder order (Brutus first, Gamma 12th, Zenith 13th) */
static const unsigned char base_order[ROSTER] = {
  F_BRUTUS, F_KESTREL, F_GIOTTO, F_REGENT, F_WEBBER, F_AURELIA, F_JADE,
  F_KITE,   F_MACK,    F_DRAKE,  F_LANCER, F_RYUKA,  F_GAMMA,   F_ZENITH};

/* ── Game State ── */

static unsigned char mode;   /* MODE_LADDER, MODE_VS, MODE_TRAIN */
static unsigned char gstate; /* GS_* */
static unsigned int gtimer;  /* state timer (bow, round end, continue, etc.) */
static unsigned char bout;   /* 0..12 (fight = bout + 1) */
static unsigned char ladder[LADDER_LEN];
static unsigned char rounds_won, rounds_lost;
static unsigned int round_timer;    /* frames left in round (2250 = 45s) */
static unsigned char first_blow;    /* 1 once first blow of round has landed */
static unsigned long points;        /* P1 score */
static unsigned char continue_ease; /* increases when player continues */
static unsigned char train_done;    /* bitmask: 0=t1, 1=t2, 2=t3, 3=combo */
static unsigned int train_end_t;    /* countdown after all 4 lessons done */
static unsigned char p_confirm[2];  /* 2P character select confirm flags */

/* Fighter state (0 = P1, 1 = P2) */
static int fx[2], fy[2];   /* subpixels (1/16 px) */
static int fvx[2], fvy[2]; /* subpixels/frame */
static unsigned char fid[2];
static unsigned int fhp[2];
static unsigned char facing[2];    /* 0=right, 1=left */
static unsigned char fst[2];       /* ST_* */
static unsigned char fatk[2];      /* current ATK_* */
static unsigned char fatk_kind[2]; /* active TRK_* if trick */
static unsigned char fatk_weak[2]; /* 1 if weak/tired trick */
static unsigned char fatk_fin[2];  /* 1 if own-combo finisher */
static unsigned char fbase_dmg[2]; /* base strength of current/last attack */
static unsigned char ftimer[2];    /* frames left in current state */
static unsigned char fatk_age[2];  /* frames elapsed in current attack */
static unsigned char fhit[2];      /* 1 if current attack already checked/hit */
static unsigned char fhit_clean[2]; /* 1 if current attack landed unblocked */
static unsigned char fflurry_n[2];  /* hits landed in current flurry */
static unsigned char air_jkick[2]; /* 1 if jump kick used during current jump */
static unsigned char blows_landed[2];
static unsigned char last_trick[2]; /* 1, 2, or 3 */

/* Buffering, runs, combos, status timers */
static unsigned char buf_atk[2];
static unsigned char buf_t[2];
static unsigned char run_len[2];
static unsigned char run_seq[2];    /* packed CB_P / CB_K */
static unsigned char run_t[2];      /* frames left to continue run */
static unsigned char combo_hits[2]; /* consecutive unblocked hits taken */
static unsigned char stagger_t[2];  /* 75 frames = 1.5s */
static unsigned int recent_dmg[2];  /* damage taken lately (for dizzy) */
static unsigned char recent_dec[2]; /* decay counter */
static unsigned char been_dizzy[2]; /* 1 if already dizzy this round */
static unsigned char invuln_t[2];   /* cannot-be-hit timer */
static unsigned char throw_cd[2];   /* 125 frames = 2.5s */
static unsigned char parry_t[2];    /* 6 frames = 0.12s */
static unsigned char trick_cd[2];   /* 100 frames = 2.0s */
static unsigned int web_t[2];       /* 250 frames = 5.0s */
static unsigned char web_hits[2];   /* hits taken while webbed */

/* Stick history for motion inputs (last 16 frames of relative dirs: bit0=D, bit1=F, bit2=B) */
static unsigned char stick_hist[2][16];
static unsigned char stick_pos[2];

/* Projectiles (bolts, web bolts, drive-by) */
static int fbx[2];
static int fbvx[2];
static unsigned char fbon[2];
static unsigned char fb_web[2];
static unsigned char fb_weak[2];

/* Giotto's brothers */
static unsigned char bro_used[2];
static unsigned char bro_left[2]; /* brothers still to spawn */
static unsigned char bro_wait[2]; /* frames until next brother */
static unsigned char bro_on[2];   /* active brother on screen */
static int bro_x[2];
static int bro_vx[2];
static unsigned char
  bro_came[2]; /* total brothers that have arrived this round */

/* Fruit pickup */
static unsigned char fruit_spawned;
static unsigned char fruit_on;
static int fruit_x;
static unsigned int fruit_t;

/* Bonus barrels */
static unsigned char bonus_type; /* 0=none, 1=5 standing, 2=10 falling */
static unsigned char bonus_n;    /* total barrels (5 or 10) */
static unsigned char barrels_left;
static unsigned char barrels_broken;
static unsigned char
  bar_st[MAX_BARRELS]; /* 0=off, 1=active, 2=waiting to fall */
static unsigned char bar_hp[MAX_BARRELS];
static int bar_x[MAX_BARRELS], bar_y[MAX_BARRELS];
static int bar_vx[MAX_BARRELS], bar_vy[MAX_BARRELS];
static unsigned char bar_drop_t;

/* AI */
static unsigned int ai_timer;
static unsigned char ai_joy;

/* Visual effects */
static unsigned char spark_t, flash_t;
static int spark_x, spark_y;

/* ── Helpers ── */

static unsigned char ai_think_frames(unsigned char f_num) {
  int t = 26 - (int)(f_num - 1) * 11 / 12 + (int)continue_ease * 2;
  if (t < 10) t = 10;
  return (unsigned char)t;
}

static unsigned char ai_guard_pct(unsigned char f_num) {
  int g = 22 + (int)(f_num - 1) * 11 / 2 - (int)continue_ease * 6;
  if (g < 10) g = 10;
  if (g > 95) g = 95;
  return (unsigned char)g;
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

static void draw_hud(void) {
  unsigned char i, max0, max1, fill0, fill1;
  unsigned char stg = roster[fid[1]].stage;
  max0 = roster[fid[0]].hp;
  max1 = roster[fid[1]].hp;
  fill0 = (unsigned char)((unsigned long)fhp[0] * 14 / max0);
  fill1 = (unsigned char)((unsigned long)fhp[1] * 14 / max1);
  if (fhp[0] && fill0 == 0) fill0 = 1;
  if (fhp[1] && fill1 == 0) fill1 = 1;
  for (i = 0; i < 14; ++i) {
    bb_set_tile((unsigned char)(2 + i), 1, i < fill0 ? TILE_HP : TILE_HP_EMPTY);
    bb_set_tile((unsigned char)(24 + i), 1,
                (13 - i) < fill1 ? TILE_HP : TILE_HP_EMPTY);
  }
  bb_text(2, 2, roster[fid[0]].name, BB_WHITE);
  bb_text(32, 2, roster[fid[1]].name, BB_WHITE);
  bb_set_tile_col(2, 3, TILE_COIN, BB_YELLOW);
  bb_num32(4, 3, points, 5, BB_YELLOW);
  if (gstate == GS_BONUS) {
    bb_text(16, 1, "BONUS ", BB_YELLOW);
    bb_num(19, 2, round_timer / 50, 2, BB_WHITE);
  } else {
    bb_num(19, 1, round_timer / 50, 2, BB_WHITE);
    bb_text(15, 3, stage_names[stg], BB_LIGHTGREY);
  }
}

static void setup_stage(unsigned char stg) {
  bb_spr_all_hide();
  bb_room(ROOM_ARENA);
  bb_split(0, 0, stage_sky[stg][0], BB_BLACK);
  bb_split(1, 4, stage_sky[stg][1], BB_BLACK);
  bb_split(2, 8, stage_sky[stg][2], BB_BLACK);
  bb_split(3, 13, BB_BLUE, BB_BLACK);
  bb_split(4, 17, BB_DARKGREY, BB_BLACK);
  bb_splits_on(5);
  bb_spr_size(SLOT_P1_HI, roster[fid[0]].size_pct > 75,
              roster[fid[0]].size_pct > 75);
  bb_spr_size(SLOT_P1, roster[fid[0]].size_pct > 75,
              roster[fid[0]].size_pct > 75);
  bb_spr_size(SLOT_P2_HI, roster[fid[1]].size_pct > 75,
              roster[fid[1]].size_pct > 75);
  bb_spr_size(SLOT_P2, roster[fid[1]].size_pct > 75,
              roster[fid[1]].size_pct > 75);
}

static void reset_fighter_round(unsigned char p, int start_x,
                                unsigned char face) {
  unsigned char i;
  fx[p] = start_x;
  fy[p] = FLOOR_SUB;
  fvx[p] = 0;
  fvy[p] = 0;
  fhp[p] = roster[fid[p]].hp;
  facing[p] = face;
  fst[p] = ST_IDLE;
  fatk[p] = ATK_NONE;
  fatk_kind[p] = TRK_NONE;
  fatk_weak[p] = 0;
  fatk_fin[p] = 0;
  fbase_dmg[p] = 0;
  ftimer[p] = 0;
  fatk_age[p] = 0;
  fhit[p] = 0;
  fhit_clean[p] = 0;
  fflurry_n[p] = 0;
  air_jkick[p] = 0;
  blows_landed[p] = 0;
  last_trick[p] = 0;
  buf_atk[p] = ATK_NONE;
  buf_t[p] = 0;
  run_len[p] = 0;
  run_seq[p] = 0;
  run_t[p] = 0;
  combo_hits[p] = 0;
  stagger_t[p] = 0;
  recent_dmg[p] = 0;
  recent_dec[p] = 0;
  been_dizzy[p] = 0;
  invuln_t[p] = 0;
  throw_cd[p] = 0;
  parry_t[p] = 0;
  trick_cd[p] = 0;
  web_t[p] = 0;
  web_hits[p] = 0;
  fbon[p] = 0;
  fb_web[p] = 0;
  bro_used[p] = 0;
  bro_left[p] = 0;
  bro_wait[p] = 0;
  bro_on[p] = 0;
  bro_came[p] = 0;
  for (i = 0; i < 16; ++i) stick_hist[p][i] = 0;
  stick_pos[p] = 0;
}

static void start_round(void) {
  setup_stage(roster[fid[1]].stage);
  bb_music((unsigned char)(roster[fid[1]].stage % 3));
  reset_fighter_round(0, STAGE_LEFT + 768, 0);
  reset_fighter_round(1, STAGE_RIGHT - 768, 1);
  round_timer = ROUND_TIME;
  first_blow = 0;
  fruit_spawned = 0;
  fruit_on = 0;
  fruit_t = 0;
  spark_t = 0;
  flash_t = 0;
  ai_joy = 0;
  ai_timer = ai_think_frames((unsigned char)(bout + 1));
  gstate = GS_BOW;
  gtimer = BOW_FRAMES;
  draw_hud();
}

static void start_fight(void) {
  rounds_won = 0;
  rounds_lost = 0;
  if (mode == MODE_LADDER)
    fid[1] = ladder[bout];
  else if (mode == MODE_TRAIN)
    fid[1] = (fid[0] == F_BRUTUS) ? F_RYUKA : F_BRUTUS;
  start_round();
}

static void start_bonus(unsigned char type) {
  unsigned char i;
  bonus_type = type;
  bonus_n = (type == 1) ? 5 : 10;
  barrels_left = bonus_n;
  barrels_broken = 0;
  round_timer = BONUS_TIME;
  setup_stage(STG_DOCKS);
  reset_fighter_round(0, STAGE_LEFT + 320, 0);
  fx[1] = STAGE_RIGHT + 1000;
  fhp[1] = 0;
  for (i = 0; i < MAX_BARRELS; ++i) {
    bar_st[i] = 0;
    bar_hp[i] = 0;
  }
  if (type == 1) {
    for (i = 0; i < 5; ++i) {
      bar_st[i] = 1;
      bar_hp[i] = 6; /* 3 light (2 dmg) or 2 heavy (3 dmg) */
      bar_x[i] = STAGE_LEFT + 1100 + (int)i * 480;
      bar_y[i] = FLOOR_SUB + 256;
      bar_vx[i] = 0;
      bar_vy[i] = 0;
    }
  } else {
    for (i = 0; i < 10; ++i) {
      bar_st[i] = 2; /* waiting to fall */
      bar_hp[i] = 1;
    }
    bar_drop_t = 25;
  }
  gstate = GS_BONUS;
  draw_hud();
}

/* ── Attack Metadata ── */

static unsigned char atk_startup(unsigned char a) {
  switch (a) {
  case ATK_LPUNCH:
    return 4; /* 0.08s (~0.083) */
  case ATK_LKICK:
    return 5; /* 0.10s (~0.100) */
  case ATK_HPUNCH:
    return 9; /* 0.18s (~0.183) */
  case ATK_HKICK:
    return 12; /* 0.24s (~0.233) */
  case ATK_SWEEP:
    return 8;
  case ATK_UPPER:
    return 7;
  case ATK_THROW:
    return 4;
  case ATK_JPUNCH:
    return 4;
  case ATK_JKICK:
    return 5;
  case ATK_FLYKICK:
    return 6;
  case ATK_HOOK:
    return 7;
  case ATK_ROUNDHOUSE:
    return 7;
  case ATK_SPINKICK:
    return 9;
  default:
    return 6;
  }
}

static unsigned char atk_recovery(unsigned char a) {
  /* Active (2) + recovery frames = open after a miss */
  switch (a) {
  case ATK_LPUNCH:
    return 6; /* +2 = 8 (0.16s, ~0.15) */
  case ATK_LKICK:
    return 6; /* +2 = 8 (0.16s, ~0.167) */
  case ATK_HPUNCH:
    return 11; /* +2 = 13 (0.26s, ~0.267) */
  case ATK_HKICK:
    return 16; /* +2 = 18 (0.36s, ~0.367) */
  case ATK_SWEEP:
    return 12;
  case ATK_UPPER:
    return 14;
  case ATK_THROW:
    return 12;
  case ATK_JPUNCH:
    return 6;
  case ATK_JKICK:
    return 6;
  case ATK_FLYKICK:
    return 10;
  case ATK_HOOK:
    return 10;
  case ATK_ROUNDHOUSE:
    return 10;
  case ATK_SPINKICK:
    return 12;
  default:
    return 12;
  }
}

static unsigned char atk_base_dmg(unsigned char a) {
  switch (a) {
  case ATK_LPUNCH:
    return 5;
  case ATK_LKICK:
    return 7;
  case ATK_HPUNCH:
    return 9;
  case ATK_HKICK:
    return 17;
  case ATK_SWEEP:
    return 13;
  case ATK_UPPER:
    return 15;
  case ATK_THROW:
    return 18;
  case ATK_JPUNCH:
    return 9;
  case ATK_JKICK:
    return 13;
  case ATK_FLYKICK:
    return 15;
  case ATK_HOOK:
    return 12;
  case ATK_ROUNDHOUSE:
    return 12;
  case ATK_SPINKICK:
    return 16;
  default:
    return 16;
  }
}

static unsigned char atk_is_low(unsigned char a, unsigned char trk) {
  if (a == ATK_LPUNCH || a == ATK_LKICK || a == ATK_SWEEP) return 1;
  if (a >= ATK_TRICK1 &&
      (trk == TRK_QUAKE || trk == TRK_SLIDE || trk == TRK_BROTHERS))
    return 1;
  return 0;
}

static unsigned char atk_is_heavy(unsigned char a) {
  return a == ATK_HKICK || a == ATK_HPUNCH || a == ATK_SWEEP ||
         a == ATK_UPPER || a == ATK_FLYKICK || a == ATK_SPINKICK;
}

/* ── Damage & Hit Resolution ── */

static void apply_knockback(unsigned char atk, unsigned char def, int kb) {
  int dir = facing[atk] ? -1 : 1;
  int nx = fx[def] + dir * kb;
  if (nx < STAGE_LEFT || nx > STAGE_RIGHT) {
    /* Defender against the wall: does not move, attacker pushed back! */
    fx[def] = nx < STAGE_LEFT ? STAGE_LEFT : STAGE_RIGHT;
    fx[atk] -= dir * kb;
    if (fx[atk] < STAGE_LEFT) fx[atk] = STAGE_LEFT;
    if (fx[atk] > STAGE_RIGHT) fx[atk] = STAGE_RIGHT;
  } else {
    fx[def] = nx;
  }
}

static void deal_hit(unsigned char atk, unsigned char def,
                     unsigned char base_dmg, unsigned char low,
                     unsigned char knock, unsigned char is_trick,
                     unsigned char unblockable, unsigned char is_heavy,
                     unsigned char is_laser, unsigned char is_web) {
  unsigned long d;
  unsigned int dmg;
  unsigned char blocked;

  /* Invulnerable while on the floor / getting up */
  if (invuln_t[def] > 0 || fst[def] == ST_DOWN) return;

  /* Counter stance turns the blow and floors the attacker */
  if (fst[def] == ST_COUNTER && !unblockable && !is_laser) {
    fst[def] = ST_IDLE;
    ftimer[def] = 0;
    fst[atk] =
      ST_IDLE; /* counter already has its own damage, no extra counter-hit bonus */
    deal_hit(def, atk, 16, 0, 1, 1, 1, 1, 0, 0);
    return;
  }

  /* Parry window turns the blow aside and leaves attacker open */
  if (parry_t[def] > 0 && !unblockable && !is_laser) {
    parry_t[def] = 0;
    fst[atk] = ST_STUN;
    ftimer[atk] = 25;
    bb_sfx(SFX_BLOCK);
    return;
  }

  /* Zenith's laser goes over crouching fighters */
  if (is_laser && (fst[def] == ST_CROUCH || fst[def] == ST_LGUARD)) return;

  /* Check guard */
  blocked = 0;
  if (!unblockable) {
    if (low && fst[def] == ST_LGUARD)
      blocked = 1;
    else if (!low && fst[def] == ST_GUARD)
      blocked = 1;
  }

  if (blocked) {
    bb_sfx(SFX_BLOCK);
    apply_knockback(atk, def, 96);
    if (is_laser) {
      dmg = 9;
    } else if (is_trick) {
      /* Guarded trick costs a sixth */
      d = (unsigned long)base_dmg * roster[fid[atk]].str_pct;
      dmg = (unsigned int)((d + 50) / 100);
      if (fatk_weak[atk]) dmg /= 2;
      dmg /= 6;
    } else {
      dmg = 0;
    }
    if (dmg > 0) {
      fhp[def] = fhp[def] > dmg ? fhp[def] - dmg : 0;
      if (atk == 0) points += (unsigned long)dmg * 10;
    }
    draw_hud();
    return;
  }

  /* Clean hit! */
  fhit_clean[atk] = 1;
  ++blows_landed[atk];

  if (is_laser) {
    if (fid[def] == F_DRAKE)
      dmg = 19; /* Drake lives through the laser (110 -> 91) */
    else
      dmg = fhp[def]; /* Ends the round (120 for Brutus) */
  } else {
    /* Scale by attacker's strength */
    d = (unsigned long)base_dmg * roster[fid[atk]].str_pct;
    dmg = (unsigned int)((d + 50) / 100);

    /* Weak / tired trick: half strength */
    if (is_trick && fatk_weak[atk]) dmg /= 2;

    /* Drake vs Zenith: 2.5x damage */
    if (fid[atk] == F_DRAKE && fid[def] == F_ZENITH) {
      dmg = (unsigned int)((unsigned long)base_dmg * roster[fid[atk]].str_pct *
                           5 / 200);
    }

    /* Counter-hit: hitting someone in the middle of their own blow */
    if (fst[def] == ST_ATK) {
      if (fid[atk] == F_DRAKE) {
        dmg = (unsigned int)(((unsigned long)base_dmg *
                                roster[fid[atk]].str_pct * 3 +
                              100) /
                             200);
      } else {
        dmg = (dmg * 5) / 4;
      }
    }

    /* Low-health rage: <= 25% HP hits 20% harder */
    if (fhp[atk] * 4 <= roster[fid[atk]].hp) {
      dmg = (dmg * 6) / 5;
    }

    /* Combo scaling: 2nd hit = 3/4, 3rd+ = 1/2 */
    if (combo_hits[def] == 1)
      dmg = (dmg * 3 + 2) / 4;
    else if (combo_hits[def] >= 2)
      dmg = (dmg + 1) / 2;
  }

  if (dmg < 1 && base_dmg > 0) dmg = 1;

  bb_sfx(SFX_HIT);
  fhp[def] = fhp[def] > dmg ? fhp[def] - dmg : 0;

  /* Scoring */
  if (atk == 0) {
    points += (unsigned long)dmg * 10;
    if (!first_blow) {
      points += 500;
      first_blow = 1;
    }
    if (fatk_fin[atk]) {
      points += 1000;
      fatk_fin[atk] = 0;
    }
  } else if (!first_blow) {
    first_blow = 1;
  }

  /* Training dummy keeps fighting */
  if (mode == MODE_TRAIN && def == 1 && fhp[1] < 20) fhp[1] = roster[fid[1]].hp;

  /* Combo & dizzy tracking */
  ++combo_hits[def];
  recent_dmg[def] += dmg;

  /* Web status */
  if (is_web) {
    web_t[def] = 250; /* 5 seconds */
    web_hits[def] = 0;
  } else if (web_t[def] > 0) {
    ++web_hits[def];
    if (web_hits[def] >= 2) {
      web_t[def] = 0;
      web_hits[def] = 0;
    }
  }

  /* Stagger on heavy blows */
  if (is_heavy && !knock) {
    stagger_t[def] = 75; /* 1.5s */
  }

  /* Knockdown, dizzy, or hurt */
  if (knock) {
    fst[def] = ST_DOWN;
    ftimer[def] = 50; /* 1.0s on the floor */
    invuln_t[def] = 52;
    if (fatk[atk] == ATK_THROW) throw_cd[def] = 125; /* 2.5s */
  } else if (!been_dizzy[def] && recent_dmg[def] >= 50) {
    been_dizzy[def] = 1;
    fst[def] = ST_DIZZY;
    ftimer[def] = 75; /* 1.5s */
  } else {
    fst[def] = ST_HURT;
    ftimer[def] = 14;
  }

  if (fatk_kind[atk] == TRK_FLURRY && !knock)
    apply_knockback(atk, def, 16);
  else
    apply_knockback(atk, def, knock ? 192 : (is_heavy ? 96 : 48));

  spark_x = (fx[def] >> 4) + 16;
  spark_y = (fy[def] >> 4) + 12;
  spark_t = 8;
  flash_t = (fhp[def] == 0) ? 6 : 2;
  draw_hud();
}

/* ── Motion Detection & Starting Attacks ── */

static void record_stick(unsigned char p, unsigned char joy) {
  unsigned char fwd = facing[p] ? BB_LEFT : BB_RIGHT;
  unsigned char back = facing[p] ? BB_RIGHT : BB_LEFT;
  unsigned char d = 0;
  if (joy & BB_DOWN) d |= 1;
  if (joy & fwd) d |= 2;
  if (joy & back) d |= 4;
  stick_pos[p] = (stick_pos[p] + 1) & 15;
  stick_hist[p][stick_pos[p]] = d;
}

/* Check stick history for sequence of 2 or 3 bits (oldest to newest within 16 frames). */
static unsigned char has_motion(unsigned char p, unsigned char a,
                                unsigned char b, unsigned char c) {
  unsigned char i, idx, stage = 0, d;
  for (i = 0; i < 16; ++i) {
    idx = (stick_pos[p] + 1 + i) & 15;
    d = stick_hist[p][idx];
    if (stage == 0) {
      if (d & a) stage = 1;
    } else if (stage == 1) {
      if (d & b) stage = 2;
    } else if (stage == 2 && c) {
      if (d & c) return 1;
    }
  }
  return c ? 0 : (stage == 2);
}

static void start_attack(unsigned char p, unsigned char atk,
                         unsigned char weak) {
  unsigned char opp = p ^ 1;
  unsigned char trk = TRK_NONE;
  unsigned char tslot = 0;
  int dist;

  fatk[p] = atk;
  fatk_weak[p] = weak;
  fatk_fin[p] = 0;
  fatk_age[p] = 0;
  fhit[p] = 0;
  fhit_clean[p] = 0;
  fflurry_n[p] = 0;
  fst[p] = ST_ATK;

  if (atk == ATK_TRICK1 || atk == ATK_TRICK2 || atk == ATK_TRICK3) {
    tslot = (unsigned char)(atk - ATK_TRICK1);
    trk = roster[fid[p]].trick[tslot];
    fatk_kind[p] = trk;
    last_trick[p] = (unsigned char)(tslot + 1);
    if (trick_cd[p] > 0) fatk_weak[p] = 1; /* tired trick! */
    trick_cd[p] = 100;                     /* 2.0s cooldown */
    if (mode == MODE_TRAIN && p == 0) train_done |= (unsigned char)(1 << tslot);
    bb_sfx(SFX_SPEC);

    if (trk == TRK_COUNTER) {
      fst[p] = ST_COUNTER;
      ftimer[p] = 30;
      fbase_dmg[p] = 16;
      return;
    }
    if (trk == TRK_STEP) {
      /* Step ends behind opponent's back */
      if (fx[p] <= fx[opp])
        fx[p] = fx[opp] + 384;
      else
        fx[p] = fx[opp] - 384;
      if (fx[p] < STAGE_LEFT) fx[p] = STAGE_LEFT;
      if (fx[p] > STAGE_RIGHT) fx[p] = STAGE_RIGHT;
      ftimer[p] = 12;
      fbase_dmg[p] = 0;
      return;
    }
    if (trk == TRK_BROTHERS) {
      if (!bro_used[p]) {
        bro_used[p] = 1;
        bro_left[p] = 3;
        bro_wait[p] = 5;
      }
      ftimer[p] = 16;
      fbase_dmg[p] = 10;
      return;
    }
    if (trk == TRK_FLURRY) {
      ftimer[p] = 30;
      fbase_dmg[p] = 3;
      return;
    }
    if (trk == TRK_RISE) {
      fvy[p] = -60;
      fbase_dmg[p] = 17;
      ftimer[p] = 22;
      return;
    }
    if (trk == TRK_CHARGE || trk == TRK_SLIDE || trk == TRK_LEAP) {
      fvx[p] = facing[p] ? -56 : 56;
      fbase_dmg[p] = (trk == TRK_CHARGE) ? 16 : (trk == TRK_LEAP ? 15 : 14);
      ftimer[p] = 20;
      return;
    }
    if (trk == TRK_GRAB) {
      fbase_dmg[p] = 18;
      ftimer[p] = 20;
      return;
    }
    if (trk == TRK_QUAKE) {
      fbase_dmg[p] = 15;
      ftimer[p] = 22;
      return;
    }
    if (trk == TRK_LASER) {
      fbase_dmg[p] = 120;
      ftimer[p] = 22;
      return;
    }
    /* Bolt / Drive-by / Nunchaku / One-inch */
    fbase_dmg[p] = (trk == TRK_ONEINCH) ? 18 : 16;
    ftimer[p] = 20;
    return;
  }

  fatk_kind[p] = TRK_NONE;

  /* Auto-throw: low punch up close against grounded opponent off cooldown */
  if (atk == ATK_LPUNCH && fy[p] == FLOOR_SUB) {
    dist = bb_abs(fx[p] - fx[opp]);
    if (dist <= THROW_DIST && fy[opp] == FLOOR_SUB && throw_cd[opp] == 0 &&
        gstate == GS_FIGHT) {
      atk = ATK_THROW;
      fatk[p] = ATK_THROW;
    }
  }

  /* Track runs & signature 3-button combos */
  if (atk == ATK_LPUNCH || atk == ATK_LKICK) {
    unsigned char btn = (atk == ATK_LPUNCH) ? CB_P : CB_K;
    if (run_t[p] == 0 || run_len[p] >= 3) {
      run_len[p] = 0;
      run_seq[p] = 0;
    }
    run_seq[p] |= (unsigned char)(btn << (run_len[p] * 2));
    ++run_len[p];
    run_t[p] = 36;
    if (run_len[p] == 2 && run_seq[p] == (CB_K | (CB_K << 2))) {
      atk = ATK_ROUNDHOUSE;
      fatk[p] = atk;
    } else if (run_len[p] == 3) {
      if (roster[fid[p]].combo && run_seq[p] == roster[fid[p]].combo) {
        fatk_fin[p] = 1;
        if (mode == MODE_TRAIN && p == 0) train_done |= 8;
      }
      if (run_seq[p] == COMBO3(CB_P, CB_P, CB_P)) {
        atk = ATK_HOOK;
        fatk[p] = atk;
      } else if (run_seq[p] == COMBO3(CB_K, CB_K, CB_K)) {
        atk = ATK_SPINKICK;
        fatk[p] = atk;
      }
    }
  }

  if (atk == ATK_JKICK) air_jkick[p] = 1;
  if (atk == ATK_FLYKICK) {
    fvx[p] =
      facing[p] ? -64 : 64; /* crosses 1/3 stage (~1280 subpx in 20 frames) */
    fvy[p] = -36;
  }

  fbase_dmg[p] = atk_base_dmg(atk);
  ftimer[p] = (unsigned char)(atk_startup(atk) + 2 + atk_recovery(atk));
}

static unsigned char pick_attack_from_input(unsigned char p, unsigned char joy,
                                            unsigned char jp,
                                            unsigned char *weak_out) {
  unsigned char fwd = facing[p] ? BB_LEFT : BB_RIGHT;
  unsigned char p_press = (jp & BTN_PUNCH) != 0;
  unsigned char k_press = (jp & BTN_KICK) != 0;
  *weak_out = 0;

  /* Both buttons at once -> weak trick 1 */
  if ((joy & BTN_PUNCH) && (joy & BTN_KICK) && (p_press || k_press)) {
    *weak_out = 1;
    return ATK_TRICK1;
  }

  /* Motion tricks (grounded) */
  if (fy[p] == FLOOR_SUB) {
    if (k_press && has_motion(p, 4, 1, 2))
      return ATK_TRICK3; /* back, down, fwd + K */
    if (k_press && has_motion(p, 1, 4, 0))
      return ATK_TRICK2; /* down, back + K */
    if (p_press && has_motion(p, 1, 2, 0))
      return ATK_TRICK1; /* down, fwd + P */
    /* 1-button C64 joystick convenience for tricks 2 & 3 */
    if (p_press && !k_press && has_motion(p, 4, 1, 2)) return ATK_TRICK3;
    if (p_press && !k_press && has_motion(p, 1, 4, 0)) return ATK_TRICK2;
  }

  /* Airborne attacks */
  if (fy[p] < FLOOR_SUB) {
    if (k_press) return ATK_JKICK;
    if (p_press) return ATK_JPUNCH;
    return ATK_NONE;
  }

  /* Grounded normals */
  if (k_press) {
    if (joy & BB_DOWN) return ATK_SWEEP;
    if (joy & BB_UP) return ATK_HKICK;
    if (joy & fwd) return ATK_FLYKICK;
    return ATK_LKICK;
  }
  if (p_press) {
    if ((joy & BB_UP) && (joy & fwd)) return ATK_UPPER;
    if (joy & BB_UP) return ATK_HPUNCH;
    if (joy & BB_DOWN) return ATK_LKICK; /* 1-button C64 low kick */
    return ATK_LPUNCH;
  }
  return ATK_NONE;
}

static void control_fighter(unsigned char p, unsigned char joy,
                            unsigned char jp) {
  unsigned char fwd = facing[p] ? BB_LEFT : BB_RIGHT;
  unsigned char back = facing[p] ? BB_RIGHT : BB_LEFT;
  unsigned char req, weak = 0;
  int spd;

  record_stick(p, joy);

  /* Cannot act while webbed, hurt, down, dizzy, stunned, or in bow */
  if (gstate == GS_BOW) return;
  if (web_t[p] > 0) return;

  /* Decrement active state timer */
  if (ftimer[p] > 0) {
    /* Input buffering or chain-cancel during attack */
    if (fst[p] == ST_ATK) {
      ++fatk_age[p];
      req = pick_attack_from_input(p, joy, jp, &weak);
      if (req != ATK_NONE) {
        /* Quick blow that landed unblocked can cancel immediately into a harder blow */
        if (fhit_clean[p] && (fatk[p] == ATK_LPUNCH || fatk[p] == ATK_LKICK) &&
            (req == ATK_HPUNCH || req == ATK_HKICK || req == ATK_SWEEP ||
             req == ATK_UPPER || req >= ATK_TRICK1)) {
          start_attack(p, req, weak);
          return;
        }
        /* Otherwise buffer the input for 10 frames (0.20s) */
        buf_atk[p] = req;
        buf_t[p] = 10;
      }
    }
    --ftimer[p];
    if (ftimer[p] == 0) {
      fst[p] = ST_IDLE;
      fatk[p] = ATK_NONE;
      fatk_kind[p] = TRK_NONE;
      fvx[p] = 0;
      combo_hits[p] = 0;
      if (buf_t[p] > 0 && buf_atk[p] != ATK_NONE) {
        req = buf_atk[p];
        buf_atk[p] = ATK_NONE;
        buf_t[p] = 0;
        start_attack(p, req, 0);
      }
    }
    return;
  }

  /* Parry: fresh tap toward opponent */
  if ((jp & fwd) && !(joy & (BB_UP | BB_DOWN | BTN_PUNCH | BTN_KICK)) &&
      fy[p] == FLOOR_SUB) {
    parry_t[p] = 6; /* 0.12s window */
  }

  /* Attacks */
  req = pick_attack_from_input(p, joy, jp, &weak);
  if (req != ATK_NONE) {
    start_attack(p, req, weak);
    return;
  }

  /* Airborne: cannot steer jump! */
  if (fy[p] < FLOOR_SUB) return;

  /* Walk & Guard */
  spd = roster[fid[p]].walk_spd;
  if (stagger_t[p] > 0) spd >>= 1;

  if (joy & back) {
    if (joy & BB_DOWN) {
      fst[p] = ST_LGUARD;
    } else {
      fst[p] = ST_GUARD;
      if (fst[p ^ 1] != ST_ATK) {
        spd = (spd * 3 + 2) / 4; /* backwards is slower than forwards */
        fx[p] += facing[p] ? spd : -spd;
      }
    }
  } else if (joy & BB_DOWN) {
    fst[p] = ST_CROUCH;
  } else if (joy & fwd) {
    fst[p] = ST_IDLE;
    fx[p] += facing[p] ? -spd : spd;
  } else {
    fst[p] = ST_IDLE;
  }

  /* Jump */
  if ((jp & BB_UP) && fy[p] == FLOOR_SUB) {
    fvy[p] = -(int)roster[fid[p]].jump_v0;
    if (joy & fwd)
      fvx[p] = facing[p] ? -spd : spd;
    else if (joy & back)
      fvx[p] = facing[p] ? spd : -spd;
    else
      fvx[p] = 0;
  }
}

/* ── AI ── */

static void ai_step(void) {
  unsigned char jp = 0, fwd, back, f_num;
  int dist;

  if (mode == MODE_TRAIN) {
    control_fighter(1, 0, 0);
    return;
  }

  if (ai_timer > 0) {
    --ai_timer;
    control_fighter(1, ai_joy, 0);
    return;
  }

  f_num = (unsigned char)(bout + 1);
  ai_timer = ai_think_frames(f_num);
  fwd = facing[1] ? BB_LEFT : BB_RIGHT;
  back = facing[1] ? BB_RIGHT : BB_LEFT;
  dist = bb_abs(fx[1] - fx[0]);
  ai_joy = 0;

  /* Guard incoming attacks based on fight difficulty */
  if (fst[0] == ST_ATK) {
    unsigned char gpct = ai_guard_pct(f_num);
    if ((bb_rnd() % 100) < gpct) {
      ai_joy = back | (atk_is_low(fatk[0], fatk_kind[0]) ? BB_DOWN : 0);
      control_fighter(1, ai_joy, 0);
      return;
    }
  }

  if (dist > 640) {
    ai_joy = fwd;
    if ((bb_rnd() & 15) == 0) jp = BTN_PUNCH;
  } else {
    unsigned char r = bb_rnd();
    if (r < 60 + f_num * 6) {
      jp = (r & 1) ? BTN_PUNCH : BTN_KICK;
      if (r & 2)
        ai_joy = BB_UP;
      else if (r & 4)
        ai_joy = BB_DOWN;
    } else if (r < 140) {
      ai_joy = back;
    } else {
      ai_joy = fwd;
    }
  }
  control_fighter(1, ai_joy, jp);
}

/* ── Attack Hitbox & Projectile Updates ── */

static void hit_barrels(unsigned char p) {
  unsigned char i, heavy, dmg;
  int reach = (int)((long)BASE_REACH * roster[fid[p]].reach_pct / 100);
  int ax = fx[p] + (facing[p] ? -reach : reach);
  heavy = atk_is_heavy(fatk[p]) || fatk[p] >= ATK_TRICK1;
  dmg = heavy ? 3 : 2;

  for (i = 0; i < bonus_n; ++i) {
    if (bar_st[i] != 1) continue;
    if (bb_abs(ax - bar_x[i]) < 512 || bb_abs(fx[p] - bar_x[i]) < 512) {
      fhit[p] = 1;
      bb_sfx(SFX_HIT);
      if (bar_hp[i] <= dmg) {
        bar_st[i] = 0;
        bar_hp[i] = 0;
        ++barrels_broken;
        --barrels_left;
        points += 1000;
        if (barrels_broken == bonus_n) {
          points += 3000 + (unsigned long)(round_timer / 50) * 100;
        }
      } else {
        bar_hp[i] -= dmg;
      }
      break;
    }
  }
}

static void update_fighter_combat(unsigned char p) {
  unsigned char opp = p ^ 1;
  unsigned char su, trk;
  int reach, dist;

  /* Tick down timers */
  if (buf_t[p] > 0) {
    --buf_t[p];
    if (buf_t[p] == 0) buf_atk[p] = ATK_NONE;
  }
  if (run_t[p] > 0) {
    --run_t[p];
    if (run_t[p] == 0) {
      run_len[p] = 0;
      run_seq[p] = 0;
    }
  }
  if (stagger_t[p] > 0) --stagger_t[p];
  if (invuln_t[p] > 0) --invuln_t[p];
  if (throw_cd[p] > 0) --throw_cd[p];
  if (parry_t[p] > 0) --parry_t[p];
  if (trick_cd[p] > 0) --trick_cd[p];
  if (web_t[p] > 0) --web_t[p];
  if (recent_dmg[p] > 0) {
    if (++recent_dec[p] >= 12) {
      recent_dec[p] = 0;
      --recent_dmg[p];
    }
  }

  /* Horizontal & vertical physics */
  if (fvx[p] != 0) fx[p] += fvx[p];
  if (fy[p] < FLOOR_SUB || fvy[p] < 0) {
    fy[p] += fvy[p];
    fvy[p] += JUMP_GRAV;
    if (fy[p] >= FLOOR_SUB) {
      fy[p] = FLOOR_SUB;
      fvy[p] = 0;
      fvx[p] = 0;
      /* Gamma's jump kick shakes the floor and floors everybody standing on it! */
      if (fid[p] == F_GAMMA && air_jkick[p] && gstate == GS_FIGHT) {
        if (fy[opp] == FLOOR_SUB) {
          deal_hit(p, opp, 4, 1, 1, 0, 1, 1, 0, 0); /* 4 * 1.45 = 6 dmg! */
        }
      }
      air_jkick[p] = 0;
      if (fst[p] == ST_ATK && (fatk[p] == ATK_JPUNCH || fatk[p] == ATK_JKICK ||
                               fatk[p] == ATK_FLYKICK)) {
        fst[p] = ST_IDLE;
        ftimer[p] = 0;
      }
    }
  }
  if (fx[p] < STAGE_LEFT) fx[p] = STAGE_LEFT;
  if (fx[p] > STAGE_RIGHT) fx[p] = STAGE_RIGHT;

  /* Active attack hit check */
  if (fst[p] == ST_ATK) {
    trk = fatk_kind[p];

    /* Flurry: 6 hits, last hit knocks down */
    if (trk == TRK_FLURRY) {
      if (fatk_age[p] >= 4 && ((fatk_age[p] - 4) % 4) == 0 &&
          fflurry_n[p] < 6) {
        reach = (int)((long)BASE_REACH * roster[fid[p]].reach_pct / 100);
        if (bb_abs(fx[p] - fx[opp]) <= reach) {
          ++fflurry_n[p];
          deal_hit(p, opp, 3, 0, fflurry_n[p] == 6, 1, 0, 0, 0, 0);
        }
      }
      return;
    }

    su = atk_startup(fatk[p]);
    if (!fhit[p] && fatk_age[p] >= su && fatk_age[p] <= su + 4) {
      if (gstate == GS_BONUS) {
        hit_barrels(p);
        return;
      }

      /* Projectile tricks spawn bolt at startup */
      if (trk == TRK_BOLT || trk == TRK_DRIVEBY) {
        fhit[p] = 1;
        fbon[p] = 1;
        fb_web[p] = (fid[p] == F_WEBBER && trk == TRK_BOLT);
        fb_weak[p] = fatk_weak[p];
        fbx[p] = fx[p] + (facing[p] ? -192 : 320);
        fbvx[p] = facing[p] ? -80 : 80;
        return;
      }

      /* Laser hits across the whole stage */
      if (trk == TRK_LASER) {
        fhit[p] = 1;
        deal_hit(p, opp, 120, 0, 1, 1, 0, 1, 1, 0);
        return;
      }

      /* Quake hits grounded opponent across wide range */
      if (trk == TRK_QUAKE) {
        fhit[p] = 1;
        if (fy[opp] == FLOOR_SUB) {
          deal_hit(p, opp, fbase_dmg[p], 1, 1, 1, 0, 1, 0, 0);
        }
        return;
      }

      /* Melee reach check */
      reach = (int)((long)BASE_REACH * roster[fid[p]].reach_pct / 100);
      if (fatk[p] == ATK_FLYKICK || trk == TRK_CHARGE || trk == TRK_SLIDE ||
          trk == TRK_LEAP || trk == TRK_GRAB) {
        reach += 256;
      }
      dist = bb_abs(fx[p] - fx[opp]);
      if (dist <= reach) {
        /* Grounded low punch misses airborne opponent */
        if (fatk[p] == ATK_LPUNCH && fy[opp] < FLOOR_SUB - 160) return;
        fhit[p] = 1;
        {
          unsigned char low = atk_is_low(fatk[p], trk);
          unsigned char knock = fatk_fin[p] || fatk[p] == ATK_SWEEP ||
                                fatk[p] == ATK_UPPER || fatk[p] == ATK_THROW ||
                                trk == TRK_RISE || trk == TRK_CHARGE ||
                                trk == TRK_GRAB || trk == TRK_SLIDE ||
                                trk == TRK_LEAP || trk == TRK_ONEINCH;
          unsigned char unblock = (fatk[p] == ATK_THROW) || (trk == TRK_GRAB);
          unsigned char is_trk = (fatk[p] >= ATK_TRICK1);
          unsigned char heavy = atk_is_heavy(fatk[p]);
          deal_hit(p, opp, fbase_dmg[p], low, knock, is_trk, unblock, heavy, 0,
                   0);
        }
      }
    }
  }
}

static void update_projectiles(void) {
  unsigned char p, opp;

  /* Bolt-vs-bolt cancellation */
  if (fbon[0] && fbon[1] && bb_abs(fbx[0] - fbx[1]) < 256) {
    fbon[0] = 0;
    fbon[1] = 0;
    bb_spr_hide(SLOT_FB1);
    bb_spr_hide(SLOT_FB2);
    bb_sfx(SFX_BLOCK);
  }

  for (p = 0; p < 2; ++p) {
    opp = p ^ 1;
    if (fbon[p]) {
      fbx[p] += fbvx[p];
      if (fbx[p] < STAGE_LEFT - 256 || fbx[p] > STAGE_RIGHT + 256) {
        fbon[p] = 0;
        bb_spr_hide(SLOT_FB1 + p);
      } else {
        bb_spr(SLOT_FB1 + p, SPR_FIREBALL, fbx[p] >> 4, FLOOR_Y + 10);
        if (bb_abs(fbx[p] - fx[opp]) < 320 && fy[opp] > FLOOR_SUB - 320) {
          unsigned char save_weak = fatk_weak[p];
          fatk_weak[p] = fb_weak[p];
          fbon[p] = 0;
          bb_spr_hide(SLOT_FB1 + p);
          deal_hit(p, opp, 16, 0, 0, 1, 0, 0, 0, fb_web[p]);
          fatk_weak[p] = save_weak;
        }
      }
    }

    /* Giotto's brothers */
    if (bro_left[p] > 0) {
      if (bro_wait[p] > 0) {
        --bro_wait[p];
      } else if (!bro_on[p]) {
        --bro_left[p];
        bro_on[p] = 1;
        bro_x[p] = facing[p] ? STAGE_RIGHT : STAGE_LEFT;
        bro_vx[p] = facing[p] ? -112 : 112;
        bro_wait[p] = 30;
      }
    }
    if (bro_on[p]) {
      bro_x[p] += bro_vx[p];
      bb_spr(SLOT_EXTRA, SPR_KICK, bro_x[p] >> 4, FLOOR_Y + 16);
      if (bb_abs(bro_x[p] - fx[opp]) < 256) {
        bro_on[p] = 0;
        ++bro_came[p];
        bb_spr_hide(SLOT_EXTRA);
        if (fy[opp] == FLOOR_SUB) {
          deal_hit(p, opp, 10, 1, 0, 0, 0, 0, 0, 0);
        }
      } else if (bro_x[p] < STAGE_LEFT - 128 || bro_x[p] > STAGE_RIGHT + 128) {
        bro_on[p] = 0;
        ++bro_came[p];
        bb_spr_hide(SLOT_EXTRA);
      }
    }
  }
}

static void update_fruit(void) {
  unsigned char p;
  if (!fruit_spawned && round_timer > 0 && round_timer <= FRUIT_AT) {
    fruit_spawned = 1;
    fruit_on = 1;
    fruit_x = STAGE_LEFT + STAGE_W / 2;
    fruit_t = FRUIT_LIFE;
  }
  if (fruit_on) {
    if (fruit_t > 0) --fruit_t;
    if (fruit_t == 0) {
      fruit_on = 0;
      bb_spr_hide(SLOT_EXTRA);
      return;
    }
    bb_spr(SLOT_EXTRA, SPR_SPARK, fruit_x >> 4, FLOOR_Y + 24);
    for (p = 0; p < 2; ++p) {
      if (bb_abs(fx[p] - fruit_x) < 128 && fy[p] == FLOOR_SUB) {
        unsigned int heal = roster[fid[p]].hp / 8;
        fhp[p] += heal;
        if (fhp[p] > roster[fid[p]].hp) fhp[p] = roster[fid[p]].hp;
        if (p == 0) points += 100;
        fruit_on = 0;
        bb_spr_hide(SLOT_EXTRA);
        bb_sfx(SFX_BLOCK);
        draw_hud();
        break;
      }
    }
  }
}

static void update_bonus(void) {
  unsigned char i;
  if (round_timer > 0) --round_timer;

  if (bonus_type == 2) {
    if (bar_drop_t > 0) {
      --bar_drop_t;
    } else {
      for (i = 0; i < bonus_n; ++i) {
        if (bar_st[i] == 2) {
          bar_st[i] = 1;
          bar_x[i] = STAGE_RIGHT - 256;
          bar_y[i] = 48 * 16;
          bar_vx[i] = -32;
          bar_vy[i] = 0;
          bar_drop_t = 75; /* drop one every 1.5s */
          break;
        }
      }
    }
    for (i = 0; i < bonus_n; ++i) {
      if (bar_st[i] != 1) continue;
      if (bar_y[i] < FLOOR_SUB + 256) {
        bar_vy[i] += 4;
        bar_y[i] += bar_vy[i];
        if (bar_y[i] >= FLOOR_SUB + 256) {
          bar_y[i] = FLOOR_SUB + 256;
          bar_vy[i] = 0;
        }
      } else {
        bar_x[i] += bar_vx[i];
        if (bar_x[i] < STAGE_LEFT - 128) {
          bar_st[i] = 0;
          --barrels_left;
        }
      }
    }
  }

  /* Draw up to 2 visible barrels in sprite slots */
  {
    unsigned char slot = SLOT_FB1;
    for (i = 0; i < bonus_n && slot <= SLOT_SPARK; ++i) {
      if (bar_st[i] == 1) {
        bb_spr(slot++, SPR_BARREL, bar_x[i] >> 4, bar_y[i] >> 4);
      }
    }
    while (slot <= SLOT_SPARK) bb_spr_hide(slot++);
  }

  if (round_timer == 0 || barrels_left == 0) {
    bonus_type = 0;
    bonus_n = 0;
    ++bout;
    start_fight();
  }
}

/* ── Rendering ── */

static unsigned char pose_spr(unsigned char p) {
  unsigned char base;
  if (fst[p] == ST_HURT || fst[p] == ST_DOWN || fst[p] == ST_DIZZY ||
      fst[p] == ST_STUN)
    base = SPR_HURT;
  else if (fst[p] == ST_ATK) {
    if (fatk[p] == ATK_LKICK || fatk[p] == ATK_HKICK || fatk[p] == ATK_SWEEP ||
        fatk[p] == ATK_JKICK || fatk[p] == ATK_FLYKICK ||
        fatk[p] == ATK_ROUNDHOUSE || fatk[p] == ATK_SPINKICK)
      base = SPR_KICK;
    else
      base = SPR_PUNCH;
  } else if (fst[p] == ST_LGUARD || fst[p] == ST_CROUCH)
    base = SPR_CROUCH;
  else if (fst[p] == ST_GUARD || fst[p] == ST_COUNTER)
    base = SPR_GUARD;
  else
    base = SPR_STAND;
  return facing[p] ? (unsigned char)(base + 1) : base;
}

static void draw_fighters(void) {
  unsigned char p, spr;
  int px, py;
  for (p = 0; p < 2; ++p) {
    if (gstate == GS_BONUS && p == 1) {
      bb_spr_hide(SLOT_P2_HI);
      bb_spr_hide(SLOT_P2);
      continue;
    }
    px = fx[p] >> 4;
    py = fy[p] >> 4;
    if (fst[p] == ST_DOWN) py += 16;
    spr = pose_spr(p);
    bb_spr(SLOT_P1_HI + p, (unsigned char)(SPR_STAND_HI + (spr - SPR_STAND)),
           px, py);
    bb_spr(SLOT_P1 + p, spr, px, py);
    bb_spr_color(SLOT_P1 + p, roster[fid[p]].col);
  }

  if (spark_t > 0) {
    --spark_t;
    if (spark_t)
      bb_spr(SLOT_SPARK, SPR_SPARK, spark_x, spark_y);
    else
      bb_spr_hide(SLOT_SPARK);
  }
  if (flash_t > 0) {
    --flash_t;
    bb_split(1, 4, stage_sky[roster[fid[1]].stage][1],
             flash_t ? ((fhp[0] == 0 || fhp[1] == 0) ? BB_RED : BB_WHITE)
                     : BB_BLACK);
  }
}

/* ── Round End & Transitions ── */

static void finish_round(void) {
  unsigned long secs = round_timer / 50;
  bb_sfx(SFX_KO);

  if (fhp[0] > fhp[1]) {
    ++rounds_won;
    /* Round-win points: base 2000 + 100/sec + health bonus (7000 perfect, 1500 >=50%, 500 <50%) */
    points += 2000 + secs * 100;
    if (fhp[0] == roster[fid[0]].hp)
      points += 7000;
    else if (fhp[0] * 2 >= roster[fid[0]].hp)
      points += 1500;
    else
      points += 500;
    bb_text(13, 10, "PLAYER 1 WINS!", BB_YELLOW);
  } else if (fhp[1] > fhp[0]) {
    ++rounds_lost;
    bb_text(13, 10, mode == MODE_VS ? "PLAYER 2 WINS!" : "   YOU LOSE   ",
            BB_RED);
  } else {
    /* A draw counts for both */
    ++rounds_won;
    ++rounds_lost;
    bb_text(15, 10, "   DRAW!  ", BB_CYAN);
  }

  gstate = GS_ROUND_END;
  gtimer = 75; /* 1.5s banner */
}

static void on_fight_won(void) {
  if (mode == MODE_VS) {
    gstate = GS_GAMEOVER;
    gtimer = 150;
    return;
  }
  if (bout + 1 >= LADDER_LEN) {
    gstate = GS_CHAMPION;
    gtimer = 200;
    bb_text(11, 12, "LADDER CHAMPION!", BB_LIGHTGREEN);
    return;
  }
  /* After 3rd fight (bout==2) -> 5 standing barrels; after 6th (bout==5) -> 10 falling barrels */
  if (bout == 2) {
    start_bonus(1);
    return;
  }
  if (bout == 5) {
    start_bonus(2);
    return;
  }
  ++bout;
  start_fight();
}

static void on_fight_lost(void) {
  if (mode == MODE_VS) {
    gstate = GS_GAMEOVER;
    gtimer = 150;
    return;
  }
  gstate = GS_CONTINUE;
  gtimer = CONT_TIME;
  bb_text(12, 10, "CONTINUE? FIRE!", BB_YELLOW);
}

/* ── Title & Select Screens ── */

static void enter_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLUE, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  bb_spr_size(SLOT_P1_HI, 0, 0);
  bb_spr_size(SLOT_P2_HI, 0, 0);
  bb_spr_size(SLOT_P1, 0, 0);
  bb_spr_size(SLOT_P2, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_FIGHT);
  gstate = GS_TITLE;
}

static void enter_select(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLUE, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  p_confirm[0] = 0;
  p_confirm[1] = 0;
  gstate = GS_SELECT;
}

static void step_title(void) {
  if (bb_btnp(BB_UP)) {
    mode = (mode + 2) % 3;
    bb_sfx(SFX_HIT);
  }
  if (bb_btnp(BB_DOWN)) {
    mode = (mode + 1) % 3;
    bb_sfx(SFX_HIT);
  }
  if (bb_btnp(BB_LEFT)) {
    fid[0] = (fid[0] + ROSTER - 1) % ROSTER;
    bb_sfx(SFX_BLOCK);
  }
  if (bb_btnp(BB_RIGHT)) {
    fid[0] = (fid[0] + 1) % ROSTER;
    bb_sfx(SFX_BLOCK);
  }
  bb_text(13, 11, mode == 0 ? "> 1P LADDER  " : "  1P LADDER  ",
          mode == 0 ? BB_LIGHTGREEN : BB_GREY);
  bb_text(13, 13, mode == 1 ? "> 2P VERSUS  " : "  2P VERSUS  ",
          mode == 1 ? BB_LIGHTGREEN : BB_GREY);
  bb_text(13, 15, mode == 2 ? "> TRAINING   " : "  TRAINING   ",
          mode == 2 ? BB_LIGHTGREEN : BB_GREY);
  bb_text(9, 21, "FIGHTER: <", BB_YELLOW);
  bb_text(19, 21, roster[fid[0]].name, roster[fid[0]].col);
  bb_text(25, 21, ">  FIRE!", BB_YELLOW);
  if (bb_btnp(BB_FIRE)) {
    points = 0;
    bout = 0;
    continue_ease = 0;
    train_done = 0;
    train_end_t = 0;
    build_ladder(fid[0]);
    if (mode == MODE_VS) {
      fid[1] = (fid[0] + 1) % ROSTER;
      enter_select();
    } else {
      start_fight();
    }
  }
}

static void step_select(void) {
  if (!p_confirm[0]) {
    if (bb_btnp1(BB_LEFT)) fid[0] = (fid[0] + ROSTER - 1) % ROSTER;
    if (bb_btnp1(BB_RIGHT)) fid[0] = (fid[0] + 1) % ROSTER;
    if (bb_btnp1(BB_FIRE)) p_confirm[0] = 1;
  }
  if (!p_confirm[1]) {
    if (bb_btnp2(BB_LEFT)) fid[1] = (fid[1] + ROSTER - 1) % ROSTER;
    if (bb_btnp2(BB_RIGHT)) fid[1] = (fid[1] + 1) % ROSTER;
    if (bb_btnp2(BB_FIRE)) {
      /* Two players cannot choose the same fighter */
      if (fid[1] == fid[0]) fid[1] = (fid[1] + 1) % ROSTER;
      p_confirm[1] = 1;
    }
  }
  bb_text(5, 14, "P1:", BB_WHITE);
  bb_text(9, 14, roster[fid[0]].name, roster[fid[0]].col);
  bb_text(24, 14, "P2:", BB_WHITE);
  bb_text(28, 14, roster[fid[1]].name, roster[fid[1]].col);
  if (p_confirm[0] && p_confirm[1]) {
    if (fid[1] == fid[0]) fid[1] = (fid[1] + 1) % ROSTER;
    start_fight();
  }
}

/* ── Main Loop ── */

int main(void) {
  unsigned char p;
  bb_init();
  enter_title();

  for (;;) {
    bb_frame();

    if (gstate == GS_TITLE) {
      step_title();
      continue;
    }
    if (gstate == GS_SELECT) {
      step_select();
      continue;
    }
    if (gstate == GS_CHALLENGER) {
      if (gtimer > 0) --gtimer;
      if (gtimer == 0) {
        mode = MODE_VS;
        enter_select();
      }
      continue;
    }
    if (gstate == GS_CONTINUE) {
      bb_num(19, 12, (gtimer + 49) / 50, 2, BB_WHITE);
      if (bb_btnp1(BB_FIRE)) {
        points = 0;
        ++continue_ease;
        start_fight();
        continue;
      }
      if (gtimer > 0) --gtimer;
      if (gtimer == 0) {
        gstate = GS_GAMEOVER;
        gtimer = 150;
        bb_text(14, 12, " GAME OVER ", BB_RED);
      }
      continue;
    }
    if (gstate == GS_GAMEOVER || gstate == GS_CHAMPION) {
      if (bb_btnp(BB_FIRE)) enter_title();
      continue;
    }
    if (gstate == GS_ROUND_END) {
      draw_fighters();
      if (gtimer > 0) --gtimer;
      if (gtimer == 0) {
        if (rounds_won >= 2 && rounds_won >= rounds_lost)
          on_fight_won();
        else if (rounds_lost >= 2)
          on_fight_lost();
        else
          start_round();
      }
      continue;
    }

    /* Harbour crowd animation */
    if ((bb_frames & 15) == 0) bb_char_scroll_down(TILE_CROWD);

    /* 2P join in the middle of a 1P fight */
    if (mode != MODE_VS && (gstate == GS_FIGHT || gstate == GS_BOW) &&
        bb_btnp2(BB_FIRE)) {
      gstate = GS_CHALLENGER;
      gtimer = 100; /* 2.0s */
      bb_text(9, 10, "NEW CHALLENGER!", BB_YELLOW);
      continue;
    }

    /* Bow phase */
    if (gstate == GS_BOW) {
      draw_fighters();
      if (gtimer > 0) --gtimer;
      if (gtimer == 0) gstate = GS_FIGHT;
      continue;
    }

    /* Bonus barrel phase */
    if (gstate == GS_BONUS) {
      facing[0] = 0;
      control_fighter(0, bb_joy1_now, bb_joy1_now & ~bb_joy1_was);
      update_fighter_combat(0);
      update_bonus();
      draw_fighters();
      if ((bb_frames & 15) == 0) draw_hud();
      continue;
    }

    /* Active fight (GS_FIGHT) */
    if (fy[0] == FLOOR_SUB && fst[0] != ST_ATK)
      facing[0] = fx[0] > fx[1] ? 1 : 0;
    if (fy[1] == FLOOR_SUB && fst[1] != ST_ATK)
      facing[1] = fx[1] > fx[0] ? 1 : 0;

    control_fighter(0, bb_joy1_now, bb_joy1_now & ~bb_joy1_was);
    if (mode == MODE_VS)
      control_fighter(1, bb_joy2_now, bb_joy2_now & ~bb_joy2_was);
    else
      ai_step();

    for (p = 0; p < 2; ++p) update_fighter_combat(p);
    update_projectiles();
    update_fruit();
    draw_fighters();

    /* Training completion check */
    if (mode == MODE_TRAIN) {
      if (train_done == 0x0F) {
        if (train_end_t == 0)
          train_end_t = 125; /* 2.5s */
        else {
          --train_end_t;
          if (train_end_t == 0) {
            mode = MODE_LADDER;
            bout = 0;
            points = 0;
            build_ladder(fid[0]);
            start_fight();
            continue;
          }
        }
      }
      continue;
    }

    /* Round clock & end check */
    if (round_timer > 0) {
      --round_timer;
      if ((round_timer % 50) == 0) draw_hud();
    }
    if (fhp[0] == 0 || fhp[1] == 0 || round_timer == 0) {
      finish_round();
    }
  }
}
