/* Brawler - one-on-one martial arts fighter (1P ladder, 2P versus, training).
 * Implements blip-spec's brawler. Made with Breadbin Studio.
 *
 *   back          high guard        down+back       low guard
 *   fire          quick punch       (close by: a throw)
 *   toward+fire   high kick         (from afar: a flying kick)
 *   back+fire     roundhouse        down+fire       low kick
 *   up+fire       hard punch        down+back+fire  sweep
 *   up+toward+fire  uppercut        motions         three fighter tricks!
 *   in the air: fire is a punch, with the stick to a side a kick
 *   2P versus:  port 2 = P1, port 1 = P2 */

#ifdef __CC65__
#pragma codesize(100) /* small rather than fast: 1 KB of the 46 */
#endif
#include <string.h>
#include "bb.h"
#include "bbgame.h"
#include "assets.h"

/* Some half a minute of the stick: the fighters need the memory. */
BB_TAPE(256);

/* The fighters' pictures are halves, in SPRITES: "ryuka stand top" to "lancer win top", 29 for each fighter in this
 * order. They are moments of recorded fighting, and a pose is one half above another, so the same legs can stand under many
 * a blow, and walk under a guard. */
enum {
  H_STAND,
  H_STAND_LEGS,
  H_WALK_LEGS,
  H_STRIDE_LEGS,
  H_GUARD,
  H_CROUCH,
  H_CROUCH_LEGS,
  H_PUNCH,
  H_LUNGE_LEGS,
  H_HARD,
  H_HURT,
  H_FALL,
  H_FALL_LEGS,
  H_DOWN,
  H_DOWN_LEGS,
  H_KNEE,
  H_KNEE_LEGS,
  H_KICK,
  H_KICK_LEGS,
  H_HIKICK,
  H_HIKICK_LEGS,
  H_SWEEP,
  H_SWEEP_LEGS,
  H_FLYKICK,
  H_FLYKICK_LEGS,
  H_UPPER,
  H_HOOK,
  H_JUMP_LEGS,
  H_WIN,
  HALVES
};
/* A pose: its upper half in the high byte, its legs in the low one */
#define POSE(top, legs) ((top) << 8 | (legs))
#define POSE_STAND      POSE(H_STAND, H_STAND_LEGS)
#define POSE_GUARD      POSE(H_GUARD, H_STAND_LEGS)
#define POSE_CROUCH     POSE(H_CROUCH, H_CROUCH_LEGS)
#define POSE_HURT       POSE(H_HURT, H_STAND_LEGS)
#define POSE_FALL       POSE(H_FALL, H_FALL_LEGS)
#define POSE_DOWN       POSE(H_DOWN, H_DOWN_LEGS)
#define POSE_STEP  POSE(H_GUARD, H_LUNGE_LEGS) /* into a punch, and out of it */
#define POSE_PUNCH POSE(H_PUNCH, H_LUNGE_LEGS)
#define POSE_HARD  POSE(H_HARD, H_LUNGE_LEGS)
#define POSE_HOOK  POSE(H_HOOK, H_LUNGE_LEGS)
#define POSE_UPPER POSE(H_UPPER, H_STAND_LEGS)
#define POSE_KNEE  POSE(H_KNEE, H_KNEE_LEGS) /* before a kick, and after it */
#define POSE_KICK  POSE(H_KICK, H_KICK_LEGS)
#define POSE_HIKICK  POSE(H_HIKICK, H_HIKICK_LEGS)
#define POSE_SWEEP   POSE(H_SWEEP, H_SWEEP_LEGS)
#define POSE_CHARGE  POSE(H_SWEEP, H_STRIDE_LEGS) /* the shoulder first */
#define POSE_JUMP    POSE(H_GUARD, H_JUMP_LEGS)
#define POSE_JPUNCH  POSE(H_PUNCH, H_JUMP_LEGS)
#define POSE_FLYKICK POSE(H_FLYKICK, H_FLYKICK_LEGS)
#define POSE_WIN     POSE(H_WIN, H_WALK_LEGS)

/* How far each half's picture is from the middle of its fighter, in pixels: an arm or a leg needs the room. These are
 * fours; 1 more: it is in the fighter's second colour. */
/* clang-format off */
static const signed char half_dx[][HALVES] = {
  {8, -4, 4, -4, -4, -8, 0, 12, 8, 8, -4, 0, 0, 0, 0, 0, 4, -4, 4, 8, -4, 0, 8, 0, 0, -4, 4, 8, 8}, /* RYUKA */
  {4, 0, -4, -4, 0, -8, -4, 4, 4, 8, 0, 0, 0, 0, 0, -4, -4, 0, 0, 0, 0, -4, 4, -4, 0, -4, 8, -4, -8}, /* BRUTUS */
  {4, 4, 0, -4, 0, -8, 0, 16, 0, 16, -4, 0, 0, 0, 0, 0, 0, -4, 8, 8, 0, -4, 4, 0, 0, -4, 8, 8, -4}, /* KESTREL */
  {4, -4, -4, -4, 12, -8, 4, 8, 4, 4, 0, 0, 0, 0, 0, -4, 4, -4, 0, -4, 4, -8, -4, -8, 8, 4, 8, 0, 0}, /* JADE */
  {0, 4, 0, 0, 8, -8, -4, 8, 4, 12, 4, 0, 0, 0, 0, -4, 4, -4, 0, 0, -4, 0, 0, 0, 0, 0, 4, 4, 0}, /* REGENT */
  {4, 4, -4, -8, 4, 0, 0, 8, 4, 8, -4, 0, 0, 0, 0, -4, 4, -4, 0, -4, 0, -4, -4, 0, 4, -4, 8, 0, -4}, /* KITE */
  {8, 0, -4, -4, 0, 4, -4, 8, 4, 8, 4, 0, 0, 0, 0, -4, 4, 0, 0, 4, 0, -8, 0, 0, 0, 0, 8, 4, 4}, /* AURELIA */
  {8, 1, 5, 1, 8, 4, -3, 8, 5, 8, 0, 1, 1, 1, 1, 1, -3, -3, 5, 1, 1, -4, 5, 1, 1, -4, 4, 5, -4}, /* MACK */
  {4, 0, 0, -4, 0, -4, 0, 12, 4, 12, -4, 0, 0, 0, 0, -4, 0, 0, 0, 4, 0, -4, 8, 0, 0, -4, 4, 8, 4}, /* DRAKE */
  {4, -4, 0, 0, 0, 0, -4, 8, 4, 12, -4, 0, 0, 0, 0, -4, 4, -4, 0, 4, 4, 0, 0, 0, 0, -4, 8, 4, 0}, /* LANCER */
};
/* clang-format on */

/* The C64's joystick has one button, and the stick says which blow it is. The opponent and the rule tests press a kick
 * too. */
#define BTN_PUNCH BB_FIRE
#define BTN_KICK  0x20
#define BTN_BOTH  (BTN_PUNCH | BTN_KICK)

/* Positions are in 1/16 pixel, times in frames (50 a second). */
#define FLOOR_Y     126 /* a standing fighter's y in pixels */
#define FLOOR_SUB   (FLOOR_Y * 16)
#define STAGE_LEFT  (16 * 16)
#define STAGE_RIGHT (256 * 16)
#define STAGE_W     (STAGE_RIGHT - STAGE_LEFT)

#define ROSTER      10
#define LADDER_LEN  9
#define ROUND_TIME  (45 * 50)
#define BOW_TIME    105
#define OVER_TIME   1200 /* the end stays so long, unless fire is pressed */
#define DEMO_AFTER  500  /* turns of the title left alone: some 25 seconds */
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
  TRK_DRIVEBY,
  TRK_NUNCHAKU,
  TRK_ONEINCH,
  TRICKS
};

enum {
  MODE_LADDER,
  MODE_VS,
  MODE_TRAIN,
  MODE_SURVIVE,
  MODES,
  MODE_DEMO = MODES
};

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
#define HIT_TRICK 32
#define HIT_WEAK  64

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
static const unsigned char trk_dmg[TRICKS] = {0,  16, 17, 16, 16, 18, 15,
                                              15, 3,  14, 0,  16, 16, 18};
static const unsigned char trk_time[TRICKS] = {0,  20, 22, 30, 20, 20, 22,
                                               20, 30, 20, 12, 20, 20, 20};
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
                                               0,
                                               0,
                                               HIT_KNOCK};

/* A run of three buttons, 2 bits each */
#define CB_P            1
#define CB_K            2
#define COMBO3(a, b, c) ((a) | (b) << 2 | (c) << 4)

typedef struct {
  char name[8];
  unsigned char col, hp;
  unsigned char walk_spd, jump_v0; /* per frame */
  unsigned char str_pct, reach_pct, size_pct;
  unsigned char stage;
  unsigned char trick[3];
  unsigned char combo; /* 0 = none */
} FighterDef;

/* clang-format off */
static const FighterDef roster[ROSTER] = {
  {"RYUKA  ", BB_WHITE, 100, 17, 80, 100, 100, 100, ROOM_THE_ISLAND, {TRK_BOLT, TRK_RISE, TRK_COUNTER}, COMBO3(CB_P, CB_P, CB_K)},
  {"BRUTUS ", BB_PURPLE, 120, 13, 70, 128, 88, 100, ROOM_THE_DOCKS, {TRK_CHARGE, TRK_GRAB, TRK_QUAKE}, COMBO3(CB_K, CB_P, CB_P)},
  {"KESTREL", BB_CYAN, 108, 23, 89, 96, 112, 100, ROOM_AIR_BASE, {TRK_LEAP, TRK_FLURRY, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
  {"JADE   ", BB_LIGHTBLUE, 96, 25, 94, 94, 114, 100, ROOM_TEMPLE, {TRK_LEAP, TRK_COUNTER, TRK_FLURRY}, COMBO3(CB_K, CB_P, CB_K)},
  {"REGENT ", BB_GREY, 106, 16, 77, 106, 102, 100, ROOM_AIR_BASE, {TRK_CHARGE, TRK_GRAB, TRK_STEP}, COMBO3(CB_P, CB_P, CB_K)},
  {"KITE   ", BB_GREEN, 98, 28, 93, 98, 112, 100, ROOM_ROOFTOP, {TRK_LEAP, TRK_COUNTER, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_P)},
  {"AURELIA", BB_YELLOW, 106, 12, 69, 108, 102, 108, ROOM_THE_DOCKS, {TRK_CHARGE, TRK_COUNTER, TRK_QUAKE}, COMBO3(CB_P, CB_K, CB_P)},
  {"MACK   ", BB_DARKGREY, 108, 20, 82, 105, 100, 100, ROOM_THE_STREET, {TRK_DRIVEBY, TRK_RISE, TRK_FLURRY}, COMBO3(CB_P, CB_P, CB_P)},
  {"DRAKE  ", BB_YELLOW, 110, 27, 91, 108, 106, 100, ROOM_PAGODA, {TRK_NUNCHAKU, TRK_ONEINCH, TRK_LEAP}, COMBO3(CB_P, CB_K, CB_K)},
  {"LANCER ", BB_WHITE, 112, 21, 87, 110, 108, 102, ROOM_COLOSSEUM, {TRK_LEAP, TRK_GRAB, TRK_SLIDE}, COMBO3(CB_K, CB_K, CB_K)},
};
/* clang-format on */

/* The stages are the rooms after the arena. A fight is in the arena, with what is
 * painted in rows 4 to 11 of the stage's room before its sky (the docks have
 * nothing painted there, and keep the arena's harbour); the hills are in the
 * room's own colour. Above it in the room is its name. Its other values: the sky's three colours
 * from the top down, the ground behind the fighters' feet, what the people stand
 * before (blue: water), what is behind the gauges, the ground in front, and the
 * tune. For a stage more, add a room and name it in the roster. */

/* The ladder, less whoever you play: Brutus is easy, and Lancer and Drake come last. (Those who share a home are three
 * apart, so nobody's absence brings the same stage twice running.) */
static const unsigned char base_order[ROSTER] = {
  F_BRUTUS, F_KESTREL, F_KITE,  F_JADE,   F_REGENT,
  F_MACK,   F_AURELIA, F_RYUKA, F_LANCER, F_DRAKE};

static unsigned char ladder[LADDER_LEN];
BB_FAST_BEGIN
static unsigned char mode, gstate;
static unsigned int gtimer; /* until the state ends */
static unsigned char bout;
static unsigned char rounds_won, rounds_lost;
static unsigned int round_timer; /* frames left */
static unsigned char second;     /* of it: frames gone */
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
static unsigned char i, p,
  opp; /* counted with, and whose turn it is, where nothing that is called does either; and the other (only in what control_fighter() and update_fighter() call) */
static int h, v; /* the height and the speed of who, or what, moves */
BB_FAST_END

/* The fighters: player 1, then player 2 or the computer */
BB_FAST_BEGIN
static int fx[2], fy[2], fvx[2], fvy[2];
static unsigned char gap;                       /* between the two, in pixels */
static unsigned char fid[2], fhp[2], facing[2]; /* 1 = left */
BB_FAST_END

/* What is 0 for both when a round starts, cleared as one: first what runs out by itself */
#define TIMERS 16
static unsigned char lines[63]; /* the ink of the half that load_half() is at */
BB_SPARE_BEGIN
static unsigned char fresh[70];
BB_SPARE_END
#define buf_t        fresh
#define run_t        (fresh + 2)
#define stagger_t    (fresh + 4)
#define invuln_t     (fresh + 6)
#define throw_cd     (fresh + 8)
#define parry_t      (fresh + 10)
#define trick_cd     (fresh + 12)
#define squat_t      (fresh + 14) /* until it jumps */
#define fst          (fresh + 16) /* ST_ */
#define ftimer       (fresh + 18) /* until it ends */
#define fatk         (fresh + 20) /* ATK_ */
#define fatk_kind    (fresh + 22) /* its TRK_ */
#define fatk_age     (fresh + 24) /* frames since it began */
#define fatk_weak    (fresh + 26) /* a tired trick */
#define fatk_fin     (fresh + 28) /* it ends the fighter's own combo */
#define fbase_dmg    (fresh + 30)
#define fhit         (fresh + 32) /* it has struck */
#define fhit_clean   (fresh + 34) /* and was not blocked */
#define fflurry_n    (fresh + 36)
#define blows_landed (fresh + 38)
#define last_trick   (fresh + 40)
#define buf_atk      (fresh + 42) /* the next attack, asked for early */
#define run_len      (fresh + 44)
#define run_seq      (fresh + 46)
#define combo_hits   (fresh + 48) /* taken in a row */
#define recent_dec   (fresh + 50)
#define been_dizzy   (fresh + 52)
#define last_blow    (fresh + 54) /* to land, an ATK_ */
#define fsuper       (fresh + 56)
#define lofted     (fresh + 58) /* sent up, open to one more on the way down */
#define fbon       (fresh + 60) /* its bolt flies */
#define pushes     (fresh + 62)
#define recent_dmg (fresh + 64)
#define swept      (fresh + 66) /* floored from below */
#define up         (fresh + 68) /* off the floor */

/* Fighting well fills the spirit gauge up to 100, which pays for a super: the first trick at twice its strength. It is
 * kept from round to round. */
#define SPIRIT_FULL 100
BB_SPARE_BEGIN
static unsigned char spirit[2];

/* The stick's last 16 frames: down 1, forward 2, back 4 */
static unsigned char push_held[2], push_age[2]; /* (and pushes) */
static unsigned char squat_joy[2];              /* which way it will jump */

/* Bolts */
static int fbx[2], fbvx[2];
static unsigned char fb_weak[2], fb_super[2];
static unsigned char bolt_hits; /* now: that is never a counter-hit */

static unsigned char fruit_spawned, fruit_on;
static unsigned int fruit_t;
BB_SPARE_END

/* The bonus round's barrels: 5 standing or 10 falling; or the 3 parts of a car */
#define CAR 3
BB_FAST_BEGIN
static unsigned char bonus_n, barrels_left, barrels_broken;
static unsigned char bar_drop_t;
BB_FAST_END
BB_SPARE_BEGIN
static unsigned char bar_st[MAX_BARRELS]; /* 1 = there, 2 = still to fall */
static unsigned char bar_hp[MAX_BARRELS];
static int bar_x[MAX_BARRELS], bar_y[MAX_BARRELS], bar_vy[MAX_BARRELS];

/* How often you began each blow (ATK_) lately; and how well the opponent, from the third fight on, knew the last one
 * before it came: up to 248, for one that comes every time */
static unsigned char habits[ATK_TRICK3 + 1];
BB_SPARE_END
BB_FAST_BEGIN
static unsigned char expected;
static unsigned char ai_timer, ai_joy, ai_press;

static unsigned char spark_t, flash_t, jolt_t;
static int spark_x, spark_y;
static unsigned char spark_ink;
static unsigned char swing[2]; /* each one's blows: this way, that way */

/* Bolts, stars, barrels: asked for while the game moves on, and drawn with the fighters. */
static unsigned char effects;
BB_FAST_END
BB_SPARE_BEGIN
static unsigned char effect_img[4], effect_y[4], effect_ink[4];
static int effect_x[4];
BB_SPARE_END

/* `x` in sixteenths of a pixel, as everything on the stage has it; `y` is its top. */
static void effect(unsigned char img, int x, unsigned char y,
                   unsigned char ink) {
  if (effects == 4) return;
  effect_img[effects] = img;
  effect_x[effects] = x >> 4;
  effect_y[effects] = y;
  effect_ink[effects++] = ink;
}

/* ── Helpers ── */

#define FWD(p)  (facing[p] ? BB_LEFT : BB_RIGHT)
#define BACK(p) (facing[p] ? BB_RIGHT : BB_LEFT)
/* (A table, for a multiplication takes 250 cycles.) */
static const FighterDef *const men[ROSTER] = {
  roster,     roster + 1, roster + 2, roster + 3, roster + 4,
  roster + 5, roster + 6, roster + 7, roster + 8, roster + 9};
static const FighterDef *__fastcall__ fighter(unsigned char p) {
  return men[fid[p]];
}

/* A quarter of the health left: out of breath, and dangerous */
static unsigned char weary(unsigned char p) {
  return fhp[p] * 4 <= fighter(p)->hp;
}

/* In the throw, or just out of it */
#define LIFTED(p) (throw_cd[p] > 90)

/* So far the way p faces */
static int __fastcall__ ahead(unsigned char p, int by) {
  return facing[p] ? -by : by;
}

BB_SPARE_BEGIN /* (the next functions' own variables too) */
  /* (An int out of an array takes 100 cycles, so in what runs every frame each is read once.) */
  static void
  keep_on_stage(unsigned char p) {
  int x = fx[p];
  if (x < STAGE_LEFT) x = STAGE_LEFT;
  if (x > STAGE_RIGHT) x = STAGE_RIGHT;
  fx[p] = x;
}

/* How near two bodies get: two of 100 stand 34 pixels apart, two fifths of a height. (At 14 they were one blob.) */
static unsigned char nearest(void) {
  return (fighter(0)->size_pct + fighter(1)->size_pct) * 11 >> 6;
}

/* Nobody goes through the other, but only over: with neither a quarter of a height above the other, they push each other
 * out. (Solid only on the floor, a flying kick went through the body and out behind its guard.) */
static void keep_apart(void) {
  static int off, in;
  off = fx[1] - fx[0];
  in = bb_abs(off);
  if (in >= 40 * 16 || bb_abs(fy[0] - fy[1]) > 340) return;
  in = nearest() * 16 - in;
  if (in <= 0) return;
  in = in > 128 ? 64 : in >> 1;
  if (off < 0) in = -in;
  fx[0] -= in;
  fx[1] += in;
  keep_on_stage(0);
  keep_on_stage(1);
}

static unsigned char reach_of(unsigned char p) { /* 58 pixels for Ryuka */
  return 37 * fighter(p)->reach_pct >> 6;
}

static unsigned char kind_of(unsigned char p) {
  return atk_kind[fatk[p]] | trk_kind[fatk_kind[p]] |
         (fatk_weak[p] ? HIT_WEAK : 0) | (fatk_fin[p] ? HIT_KNOCK : 0);
}

/* ── Words ── */

/* The fixed lines of text: where they stand, their colour, and what they say. (A table, because a call of bb_text with
 * constants takes twice the memory.) */
enum {
  W_CHALLENGER,
  W_CHOOSE,
  W_CONTINUE,
  W_FINAL,
  W_ROUND,
  W_OF_9,
  W_BONUS,
  W_DRAW,
  W_PERFECT,
  W_GREAT,
  W_WINNER,
  W_TIME,
  W_VITAL,
  W_PURE,
  W_SINCE,
  W_BEST,
  W_SHADOW
};
static const struct word {
  unsigned char x, y, ink;
  const char *text;
} words[] = {{12, 8, BB_YELLOW, "NEW CHALLENGER!"},
             {13, 13, BB_YELLOW, "CHOOSE FIGHTER"},
             {12, 8, BB_YELLOW, "CONTINUE? FIRE!"},
             {14, 6, BB_YELLOW, "FINAL ROUND"},
             {16, 6, BB_YELLOW, "ROUND"},
             {14, 8, BB_WHITE, "FIGHT   OF 9"},
             {15, 3, BB_YELLOW, "  BONUS!  "},
             {18, 8, BB_WHITE, "DRAW"},
             {16, 8, BB_YELLOW, "PERFECT"},
             {17, 8, BB_YELLOW, "GREAT"},
             {14, 8, BB_WHITE, "WINNER"},
             {9, 9, BB_WHITE, "TIME"},
             {20, 9, BB_WHITE, "VITAL"},
             {5, 8, BB_WHITE, "THE WHOLE LADDER, NO CONTINUE"},
             {5, 8, BB_WHITE, "SCORE SINCE THE LAST CONTINUE"},
             {14, 9, BB_YELLOW, "BEST"},
             {14, 8, BB_YELLOW, "YOUR SHADOW"}};

BB_FAST_BEGIN
static unsigned char stage; /* the room */
static unsigned char day;   /* its sky is bright: black words, else 255 */
BB_FAST_END

static void say(unsigned char w) {
  static const struct word *it;
  it = words + w;
  bb_text(it->x, it->y, it->text, it->y > 3 ? it->ink & day : it->ink);
}

/* Letters four rows high and as wide (M and W five), out of the font's and the tiles of a quarter cell each */
static void big(const char *text, unsigned char at, unsigned char row) {
  static unsigned char x, y, q, a, b, wide;
  static const unsigned char *from;
  static const char *s;
  for (s = text; *s; ++s, at += wide) {
    from = (const unsigned char *)bb_tile_picture(*s & 64 ? *s & 31 : *s);
    wide = 4 + (*from & 1);
    for (y = row; y < row + 4; ++y) {
      a = *from++ << 1;
      a |= a >> 1; /* bold */
      b = *from++ << 1;
      b |= b >> 1;
      for (x = at; x < at + 4; ++x) {
        q = a >> 7 | (a >> 5 & 2) | (b >> 5 & 4) | (b >> 3 & 8);
        if (q)
          bb_set_tile_col(x, y, TILE_LOGO - 15 + q,
                          (y < row + 2 ? BB_WHITE : BB_YELLOW) & day);
        a <<= 2;
        b <<= 2;
      }
    }
  }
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
  return 26 - fight * bb_by_ai(8, 11, 14) / 8 + continue_ease * 2;
}

/* How sharp the opponent is, in a hundredth: from -45 in the first fight to 80 in the last (45 CHILL, 110 WICKED). Below zero it stands and
 * hesitates that often. */
static signed char ai_sharp(void) {
  return bout * bb_by_ai(90, 125, 155) / 8 - 45 - continue_ease * 12;
}

/* How often it guards a blow, in a hundred: quick ones much less than those that hurt, and more the better it knows the
 * blow. */
static unsigned char ai_guard_pct(unsigned char hurts) {
  signed char sharp = ai_sharp();
  return (hurts ? 55 + sharp * 2 / 5 : 22 + sharp / 5) + (expected >> 2);
}

static void build_ladder(unsigned char player_id) {
  unsigned char i, n = 0;
  for (i = 0; i < ROSTER; ++i)
    if (base_order[i] != player_id) ladder[n++] = base_order[i];
}

/* ── The screen ── */

#define ALL 255
static unsigned char
  bar[2]; /* how much of it is drawn, of 14; or ALL is to be */
static void draw_bar(unsigned char who) {
  unsigned char p = who, i, on, was = bar[p],
                full = fhp[p] * 14u / fighter(p)->hp;
  if (fhp[p] && full == 0) full = 1;
  bar[p] = full;
  for (i = 0; i < 14; ++i) { /* both empty towards the clock */
    on = i < full;
    if (was == ALL || on != (i < was))
      bb_set_tile_col(p ? 36 - i : 3 + i, 1, on ? TILE_HP : TILE_HP_EMPTY,
                      on ? BB_YELLOW : BB_RED);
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
  unsigned char at, x = p ? 29 : 10, on = p ? -1 : 1, has = spirit[p];
  if (has == SPIRIT_FULL) {
    bb_text(p ? 24 : 10, 2, p ? "SUPER " : " SUPER", BB_YELLOW);
    return;
  }
  for (at = 17; at <= 6 * 17; at += 17, x += on) /* towards the clock */
    if (has >= at)
      bb_set_tile_col(x, 2, TILE_HP, BB_CYAN);
    else
      bb_set_tile_col(x, 2, TILE_HP_EMPTY, BB_BLACK);
}

/* The first opponents up the ladder have no spirit. */
static void gain_spirit(unsigned char who, unsigned char by) {
  unsigned char p = who;
  if (spirit[p] == SPIRIT_FULL || fsuper[p] ||
      (p && mode != MODE_VS && bout < 4))
    return;
  spirit[p] += by;
  if (spirit[p] >= SPIRIT_FULL) {
    spirit[p] = SPIRIT_FULL;
    bb_sfx(SFX_SPEC);
  }
  draw_spirit(p);
}

static void draw_hud(void) {
  draw_bar(0);
  if (gstate != GS_BONUS) draw_bar(1);
  bb_score(5, 3, points, 1, BB_WHITE);
}

static void draw_clock(void) {
  unsigned char secs = round_timer / 50;
  draw_digit(19, secs / 10);
  draw_digit(20, secs % 10);
}

/* What stays: the sides of the clock's plate, and the rounds won */
static void draw_plate(void) {
  for (i = 0; i < 2; ++i) {
    bb_set_tile_col(18, i, TILE_CLOCK_LEFT, BB_WHITE | 8);
    bb_set_tile_col(21, i, TILE_CLOCK_RIGHT, BB_WHITE | 8);
    draw_won(17 - i, i < rounds_won);
    if (gstate != GS_BONUS) draw_won(22 + i, i < rounds_lost);
  }
}

/* Two tables of 256: each byte with its pixels in reverse, hires and multicolour */
BB_SPARE_BEGIN
static unsigned char mirror[2][256];
BB_SPARE_END

/* Fighter `who`'s face at x, y, in the characters from `tile` on. (In TILES it is after the 256, in the roster's order:
 * each its upper two and its lower two.) `flip`: it looks left, so its pixels go the other way round. */
static void put_face(unsigned char who, unsigned char tile, unsigned char x,
                     unsigned char y, unsigned char flip) {
  unsigned char i, k, b, part = MORE_FACE_RYUKA + who * 4, left = flip,
                         at = tile;
  const unsigned char *from;
  unsigned char *to = (unsigned char *)bb_tile_picture(at);
  for (i = 0; i < 4; ++i) {
    k = part + (i ^ left);
    bb_set_tile_col(x + (i & 1), y + (i >> 1), at + i, bb_more_color[k]);
    from = bb_more_tiles[k];
    for (k = 0; k < 8; ++k) {
      b = from[k];
      *to++ = left ? mirror[1][b] : b;
    }
  }
}

/* The face of player p at cell x of the gauges, and the name */
static void draw_face(unsigned char p, unsigned char x) {
  put_face(fid[p], TILE_FACE + p * 4, x, 0, p);
  bb_text(p ? 30 : 3, 2, fighter(p)->name, BB_WHITE);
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
/* All above the people's heads, as it is without words. (Two tiles at a time, straight to the screen: in less than a frame.) */
static void draw_sky(void) {
  static unsigned char i, tile, hills;
  hills = room_hills[stage];
  i = 0;
  do {
#define SKY_TILE(at)                                                           \
  BB_SCREEN[(at) + i] = tile = BB_SPARE_2[(at) + i];                           \
  BB_COLOR[(at) + i] =                                                         \
    (unsigned char)(tile - TILE_SOLID) < 3 ? hills : bb_tile_color[tile];
    SKY_TILE(160)
    SKY_TILE(320)
  } while (++i < 160);
}
BB_SPARE_END
static void draw_ends(unsigned char stg) {
  static unsigned char x, y;
  for (y = 4; y < 20; ++y)
    for (x = 0; x < 40; x += x == 1 ? 37 : 1)
      bb_set_tile(x, y, room_end[stg] + (x & 1));
}

/* The name painted in the stage's room, in its place in the bar */
static void show_name(void) {
  bb_text(15, 3, "          ", BB_WHITE);
  memcpy(BB_SCREEN + 135, BB_SPARE_2 + 135, 10);
}

static void setup_stage(unsigned char stg) {
  unsigned char i;
  stage = stg;
  day = (1 << room_sky_low[stg]) & (1 << BB_CYAN | 1 << BB_YELLOW) ? 0 : 255;
  show_room(ROOM_ARENA, stg); /* (which is the docks') */
  bb_room_get(stg == ROOM_THE_DOCKS ? ROOM_ARENA : stg, BB_SPARE_2);
  draw_sky();
  if (room_people[stg] != BB_BLUE) /* no water, so no waves */
    for (i = 0; i < 80; ++i)
      if ((BB_COLOR[600 + i] & 15) == BB_CYAN) BB_SCREEN[600 + i] = 32;
  draw_ends(stg);
  memcpy(BB_SPARE_2 + 160, BB_SCREEN + 160, 320); /* (with the ends) */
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
  bar[0] = bar[1] = ALL;
  draw_hud();
  draw_clock();
  draw_plate();
}

/* ── Rounds ── */

static unsigned char load_half(void);
static unsigned int pick_pose(unsigned char who);
BB_SPARE_BEGIN
static unsigned char got[2];
static int shown_x[2];
static unsigned int pose_of[2];
static unsigned char left_of[2], shakes, turned;
BB_SPARE_END

static void place_fighters(int x0, int x1) {
  memset(fresh, 0, sizeof fresh);
  fx[0] = x0;
  fx[1] = x1;
  for (p = 0; p < 2; ++p) {
    fy[p] = FLOOR_SUB;
    fvx[p] = fvy[p] = 0;
    fhp[p] = fighter(p)->hp;
    facing[p] = p;
    shown_x[p] = fx[p] >> 4;
  }
  while (load_half() &&
         got[1] <= H_STAND_LEGS); /* (the others come meanwhile) */
  spark_t = flash_t = second = 0;
}

static void show_beaten(void) {
  bb_text(15, 8, "BEATEN", BB_WHITE & day);
  bb_num(22, 8, beaten, beaten > 9 ? 2 : 1, BB_WHITE & day);
}

/* One for each fight up the ladder, those of the lessons, and what the demo and every end say */
enum { TIP_LESSONS = LADDER_LEN, TIP_PRESS_FIRE = TIP_LESSONS + 5 };
static const char *const tips[TIP_PRESS_FIRE + 1] = {
  "HOLD AWAY TO GUARD, LOW WITH DOWN",
  "CHANGE BLOWS TO FILL THE BLUE GAUGE",
  "GAUGE FULL? DOWN, THEN TOWARD+FIRE",
  "STRIKE WHEN THEY MISS, NOT BEFORE",
  "THEY ONLY GUARD? FIRE UP CLOSE THROWS",
  "JUMPED AT? FIRE WITH UP+TOWARD",
  "TAP TOWARD THEM TO TURN A BLOW ASIDE",
  "LANDED A LOW KICK? GO ON WITH UP+FIRE",
  "THEY LEARN YOUR HABITS: HAVE NONE",
  "DOWN, THEN TOWARD+FIRE",
  "DOWN, THEN AWAY+FIRE",
  "AWAY, DOWN, TOWARD+FIRE",
  "     FIRE      FIRE      FIRE",
  "WELL DONE!",
  "PRESS FIRE"};

/* Tip n, at the bottom */
static void tip(unsigned char n) {
  const char *s = tips[n];
  for (i = 2; i < 38; ++i) bb_set_tile(i, 23, 32);
  bb_text((40 - strlen(s)) / 2, 23, s, BB_WHITE);
}

/* The next lesson: a trick, or the fighter's own run of quick blows */
static unsigned char taught;
static void show_lesson(void) {
  unsigned char n = TIP_LESSONS, x = 5, run = train_done;
  for (taught = run; run & 1; run >>= 1) ++n;
  tip(n);
  if (n == TIP_LESSONS + 3)
    for (run = fighter(0)->combo; run; run >>= 2, x += 10)
      if (run & CB_K) bb_text(x, 23, "DOWN+", BB_WHITE);
}

static void start_round(void) {
  unsigned char stg = fighter(1)->stage;
  place_fighters(STAGE_LEFT + 768, STAGE_RIGHT - 768);
  round_timer = ROUND_TIME;
  first_blow = shout_t = fruit_spawned = fruit_on = 0;
  ai_joy = ai_press = expected = 0;
  memset(habits, 0, sizeof habits);
  ai_timer = ai_think_frames(bout);
  gstate = GS_BOW;
  gtimer = BOW_TIME;
  setup_stage(stg);
  if (shadow == 1) {
    say(W_SHADOW);
  } else if (mode == MODE_SURVIVE) {
    show_beaten();
  } else if (mode == MODE_LADDER) {
    say(W_OF_9);
    bb_num(20, 8, bout + 1, 1, BB_WHITE & day);
    tip(bout);
  } else if (mode == MODE_DEMO) {
    tip(TIP_PRESS_FIRE);
  } else if (mode == MODE_TRAIN) {
    show_lesson();
  }
  if (rounds_won && rounds_lost) {
    say(W_FINAL);
  } else {
    say(W_ROUND);
    bb_num(22, 6, rounds_won + rounds_lost + 1, 1, BB_YELLOW & day);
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
  bonus_n = barrels_left = n;
  barrels_broken = 0;
  round_timer = BONUS_TIME;
  place_fighters(STAGE_LEFT + 320, STAGE_RIGHT + 1000);
  for (i = 0; i < n; ++i) {
    bar_x[i] = n == 10 ? STAGE_RIGHT - 256
                       : STAGE_LEFT + 1100 + i * (n == CAR ? 768 : 544);
    bar_y[i] = 48 * 16;
    bar_vy[i] = 0;
    bar_st[i] = 2;
    /* 3 light blows or 2 heavy ones; the car 9 or 6 each */
    bar_hp[i] = n == 10 ? 1 : n == CAR ? 18 : 6;
    if (
      n < 10 &&
      i <
        4) { /* (There are sprites for four: the fifth comes down when there is one to spare.) */
      bar_st[i] = 1;
      bar_y[i] = FLOOR_SUB + 256;
    }
  }
  bar_drop_t = 25;
  gstate = GS_BONUS;
  setup_stage(ROOM_THE_DOCKS);
}

/* ── Hits ── */

BB_SPARE_BEGIN /* (the functions' own variables too, from here on) */

  static void
  shift(unsigned char p, int by) {
  fx[p] += by;
}

/* A blow drives the two apart, and the next of a run steps in after it. */
#define PUSH 200 /* 12 pixels, a seventh of a height */
/* Returns 1 if def is against the wall. */
static unsigned char apply_knockback(unsigned char atk, unsigned char on,
                                     int push) {
  unsigned char def = on;
  int by = ahead(atk, push), x = fx[def] += by;
  keep_on_stage(def);
  if (fx[def] == x) return 0;
  shift(atk, -by); /* the attacker is pushed back */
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

/* What both are to be seen in (changes p) */
static void pose_both(void) {
  for (p = 0; p < 2; ++p) {
    pose_of[p] = pick_pose(p);
    left_of[p] = facing[p] ^ turned;
  }
}

/* The light where a blow of atk's meets def, as high as its fist or foot */
static void light(unsigned char atk, unsigned char def) {
  static const unsigned char blow_up[ATTACKS] = {
    33, 40, 16, 48, 52, 2, 56, 33, 33, 27, 27, 42, 52, 52, 40, 40, 40};
  unsigned char was;
  spark_x = (fx[def] * 3 + fx[atk]) >> 2;
  spark_y = (fy[def] >> 4) -
            (swept[def] && fatk[atk] >= ATK_TRICK1 ? 2 : blow_up[fatk[atk]]);
  spark_t = (bb_frames - 1) | 1; /* the frame it began: never 0 */
  spark_ink = BB_YELLOW;
  /* Both are seen as the blow meets, for five frames; the fight goes on meanwhile. */
  was = p;
  pose_both();
  shakes = def + 1;
  p = was;
}

BB_FAST_BEGIN
static unsigned char atk, def, kind, gain, air, thrown;
static unsigned int dmg, strong;
BB_FAST_END
/* A blow on a guard, or turned aside: a light too, but short and blue */
static void block(void) {
  bb_sfx(SFX_BLOCK);
  light(atk, def);
  spark_t -= 2;
  spark_ink = BB_CYAN;
}

/* A blow of a kind (HIT_) by `by` reaches `on`. Returns 1 if it lands. */
static unsigned char deal_hit(unsigned char by, unsigned char on,
                              unsigned char base, unsigned char how) {
  atk = by;
  def = on;
  kind = how;
  strong = base * fighter(atk)->str_pct;
  air = lofted[def] && fvy[def] > 0;

  if (!air && (invuln_t[def] || fst[def] == ST_DOWN)) return 0;
  if (fsuper[def] && fst[def] == ST_ATK &&
      fatk_age[def] < atk_startup[ATK_TRICK1])
    return 0; /* a super on its way out */

  if (!(kind & HIT_SURE)) {
    if (fst[def] == ST_COUNTER) { /* turns the blow and floors the attacker */
      fst[def] = ST_IDLE;
      fst[atk] = ST_IDLE;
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
      block();
      return 0;
    }
  }

  dmg = (strong + 50) / 100;
  if ((kind & (HIT_TRICK | HIT_WEAK)) == (HIT_TRICK | HIT_WEAK)) dmg /= 2;

  if (!(kind & HIT_SURE) &&
      fst[def] == (kind & HIT_LOW ? ST_LGUARD : ST_GUARD)) {
    block();
    apply_knockback(atk, def, 96);
    lose(atk, def, kind & HIT_TRICK ? dmg / 6 : 0);
    draw_hud();
    return 0;
  }

  fhit_clean[atk] = 1;
  ++blows_landed[atk];
  gain = fatk[atk] == last_blow[atk] ? 1 : 8;
  last_blow[atk] = fatk[atk];
  if (fatk_fin[atk]) gain += 20;

  if (!bolt_hits && fst[def] == ST_ATK &&
      fatk_age[def] <= atk_startup[fatk[def]] + 2) {
    shout(" COUNTER! "); /* before it was over */
    gain += 12;
    dmg = fid[atk] == F_DRAKE ? (strong * 3 + 100) / 200 : dmg * 5 / 4;
  }
  if (weary(atk)) dmg = dmg * 6 / 5; /* rage */
  if (combo_hits[def] == 1)
    dmg = (dmg * 3 + 2) / 4;
  else if (combo_hits[def])
    dmg = (dmg + 1) / 2;
  if (dmg == 0 && base) dmg = 1;

  bb_sfx(kind & HIT_KNOCK ? SFX_CRACK : kind & HIT_HEAVY ? SFX_GROAN : SFX_HIT);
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
  if (mode == MODE_TRAIN && def == 1 && fhp[1] < 20) fhp[1] = fighter(1)->hp;

  ++combo_hits[def];
  recent_dmg[def] += dmg;

  swept[def] = kind & HIT_LOW;
  thrown = fatk[atk] == ATK_THROW || fatk_kind[atk] == TRK_GRAB;
  if (kind & HIT_KNOCK) {
    set_state(def, ST_DOWN, 50);
    invuln_t[def] = 52;
    if (thrown) throw_cd[def] = 125;
    lofted[def] = 0;
    if (!air && (fatk[atk] == ATK_UPPER || fatk_kind[atk] == TRK_RISE)) {
      lofted[def] = 1;
      fvy[def] = -64;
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
      thrown) {
    shout("  CRASH!  ");
    bb_sfx(SFX_CRASH);
    fvy[def] = -40; /* up it, and down before it */
    fvx[def] = ahead(def, 8);
    lose(atk, def, 5);
    gain += 15;
  }
  gain_spirit(atk, gain);

  if (!thrown) { /* (that is felt when the body lands) */
    light(atk, def);
    if (kind & (HIT_HEAVY | HIT_KNOCK)) jolt_t = 6;
  }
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

BB_FAST_BEGIN /* the one whose turn it is, and its stick: for all that control_fighter() calls */
  static unsigned char joy,
  req, weak, spd;
static int pace;
BB_FAST_END

static void record_stick(void) {
  unsigned char push = joy & FWD(p) ? PUSH_FWD : joy & BACK(p) ? PUSH_BACK : 0;
  if (push_age[p] < 255) ++push_age[p];
  if (joy & BB_UP) {
    pushes[p] = 0;
    push_held[p] = 0;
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
static unsigned char trick_asked(void) {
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

/* What they shout with a trick, and with every other hard blow */
static unsigned char yelled[2];
static const unsigned char yells[ROSTER] = {
  SFX_YELL,      SFX_YELL_LOW, SFX_YELL_HIGH, SFX_YELL_HIGH, SFX_YELL_LOW,
  SFX_YELL_HIGH, SFX_YELL,     SFX_YELL_LOW,  SFX_SHRIEK,    SFX_YELL};

static void start_trick(unsigned char slot) {
  unsigned char trk = fighter(p)->trick[slot];
  fatk_kind[p] = trk;
  last_trick[p] = slot + 1;
  if (trick_cd[p] && !fsuper[p]) fatk_weak[p] = 1;
  trick_cd[p] = 100;
  if (mode == MODE_TRAIN && p == 0) train_done |= 1 << slot;
  bb_sfx(yells[fid[p]]);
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
  case TRK_RISE:
    fvy[p] = -60;
    break;
  case TRK_CHARGE:
  case TRK_SLIDE:
  case TRK_LEAP:
    fvx[p] = ahead(p, 56);
  }
}

static void start_attack(unsigned char blow, unsigned char weakly) {
  atk = blow;

  if (p == 0) {
    expected = bout > 1 ? habits[atk] : 0;
    ai_notice(habits, sizeof habits, atk);
  }
  /* The next blow of a run steps in after the body the last one pushed back. */
  if (fhit_clean[p] && run_t[p]) shift(p, ahead(p, PUSH));
  fatk[p] = atk;
  fsuper[p] = atk == ATK_TRICK1 && spirit[p] == SPIRIT_FULL;
  fatk_weak[p] = weakly && !fsuper[p];
  fatk_kind[p] = TRK_NONE;
  fatk_fin[p] = 0; /* (Each on its own: a third of the bytes.) */
  fatk_age[p] = 0;
  fhit[p] = 0;
  fhit_clean[p] = 0;
  fflurry_n[p] = 0;
  fst[p] = ST_ATK;
  swing[p] ^= 1;

  yelled[p] = 1;
  if (atk >= ATK_TRICK1) {
    start_trick(atk - ATK_TRICK1);
    return;
  }

  if (atk == ATK_LPUNCH && !up[p] && !up[opp] && throw_cd[opp] == 0 &&
      gstate == GS_FIGHT && gap <= nearest() + throw_reach)
    atk = ATK_THROW;

  if (atk == ATK_LPUNCH || atk == ATK_LKICK) { /* runs of buttons */
    if (run_t[p] == 0 || run_len[p] >= 3) {
      run_len[p] = 0;
      run_seq[p] = 0;
    }
    run_seq[p] |= (atk == ATK_LPUNCH ? CB_P : CB_K) << (run_len[p] * 2);
    ++run_len[p];
    run_t[p] = 36;
    if (run_seq[p] == COMBO3(CB_K, CB_K, 0)) atk = ATK_ROUNDHOUSE;
    if (run_seq[p] == COMBO3(CB_P, CB_P, CB_P)) atk = ATK_HOOK;
    if (run_seq[p] == COMBO3(CB_K, CB_K, CB_K)) atk = ATK_SPINKICK;
    if (run_seq[p] == fighter(p)->combo) {
      fatk_fin[p] = 1;
      if (mode == MODE_TRAIN && p == 0) train_done |= 8;
    }
  }

  if (atk == ATK_FLYKICK) { /* across a third of the stage */
    fvx[p] = ahead(p, 46);
    fvy[p] = -50;
  }

  fatk[p] = atk;
  fbase_dmg[p] = atk_dmg[atk];
  ftimer[p] = atk_startup[atk] + 2 + atk_recovery[atk];
  yelled[p] = atk_kind[atk] & HIT_HEAVY && bb_frames & 1;
  if (yelled[p]) bb_sfx(yells[fid[p]]);
}

static unsigned char pick_attack(unsigned char jp) {
  unsigned char kick = jp & BTN_KICK, fwd = joy & FWD(p), trick;
  if ((joy & BTN_BOTH) == BTN_BOTH) return ATK_TRICK1; /* (a weak one) */
  if (up[p])
    return kick || joy & (BB_LEFT | BB_RIGHT | BB_DOWN) ? ATK_JKICK
                                                        : ATK_JPUNCH;

  trick = trick_asked();
  if (trick) return trick;

  if (kick)
    return joy & BB_DOWN ? ATK_SWEEP
           : joy & BB_UP ? ATK_HKICK
           : fwd         ? ATK_FLYKICK
                         : ATK_LKICK;
  if (joy & BB_UP) return fwd ? ATK_UPPER : ATK_HPUNCH;
  if (joy & BB_DOWN) return joy & (BB_LEFT | BB_RIGHT) ? ATK_SWEEP : ATK_LKICK;
  if (fwd) return gap > reach_of(p) ? ATK_FLYKICK : ATK_HKICK;
  return joy & BACK(p) ? ATK_ROUNDHOUSE : ATK_LPUNCH;
}

static void control_fighter(unsigned char who, unsigned char stick,
                            unsigned char jp) {
  p = who;
  opp = p ^ 1;
  joy = stick;

  record_stick();
  weak = (joy & BTN_BOTH) == BTN_BOTH;
  /* Stick and button are rarely pressed in the same fiftieth of a second. A jump begins with three frames in the knees,
   * and the button then still gives the blow of a stick held up; and a quick punch of as few frames becomes the blow of
   * the way the stick is pushed just after. */
  if (squat_t[p]) {
    if (joy & BB_UP)
      squat_joy[p] = joy;
    else if (jp & BTN_BOTH)
      joy |= squat_joy[p];
  }

  if (ftimer[p]) {
    if (fst[p] == ST_ATK) {
      ++fatk_age[p];
      req = jp & BTN_BOTH ? pick_attack(jp) : ATK_NONE;
      if (req) {
        /* a quick blow that landed can go straight into a harder one; others wait */
        if (fhit_clean[p] && (fatk[p] == ATK_LPUNCH || fatk[p] == ATK_LKICK) &&
            ((req >= ATK_HPUNCH && req <= ATK_UPPER) || req >= ATK_TRICK1)) {
          start_attack(req, weak);
          return;
        }
        buf_atk[p] = req;
        buf_t[p] = 10;
      } else if (fatk[p] == ATK_LPUNCH && fatk_age[p] < 4 && !up[p] &&
                 jp & (BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT)) {
        --run_len[p];
        run_seq[p] &= ~(3 << run_len[p] * 2);
        start_attack(pick_attack(BTN_PUNCH), 0);
        return;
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
        start_attack(buf_atk[p], 0);
      }
    }
    return;
  }

  if (jp & FWD(p) && !(joy & (BB_UP | BB_DOWN | BTN_BOTH)) && !up[p])
    parry_t[p] = 6;

  if (jp & BTN_BOTH) {
    start_attack(pick_attack(jp), weak);
    return;
  }
  if (up[p]) return; /* a jump cannot be steered */

  fst[p] = ST_IDLE;
  if (squat_t[p]) {
    if (squat_t[p] > 1) return;
    joy = squat_joy[p];
  }
  if (!joy) return;
  spd = fighter(p)->walk_spd;
  if (stagger_t[p]) spd >>= 1;
  pace = 0;
  if (joy & BACK(p)) {
    spd = (unsigned char)(spd * 3 + 2) >> 2;
    pace = -ahead(p, spd);
    fst[p] = joy & BB_DOWN ? ST_LGUARD : ST_GUARD;
    if (!(joy & BB_DOWN) && fst[opp] != ST_ATK) shift(p, pace);
  } else if (joy & BB_DOWN) {
    fst[p] = ST_CROUCH;
  } else if (joy & FWD(p)) {
    pace = ahead(p, spd);
    shift(p, pace);
  }

  if (squat_t[p]) {
    fvy[p] = -(int)fighter(p)->jump_v0;
    fvx[p] = pace;
  } else if (jp & BB_UP) {
    squat_t[p] = 4;
    squat_joy[p] = joy;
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
  {24, 0, 18, 16, 12, 0, 12, 0, 18},   /* Jade */
  {25, 0, 12, 16, 16, 0, 14, 0, 17},   /* Regent */
  {27, 22, 10, 16, 0, 0, 10, 0, 15},   /* Kite */
  {26, 0, 16, 14, 16, 0, 10, 0, 18},   /* Aurelia */
  {34, 0, 9, 0, 20, 10, 9, 0, 18},     /* Mack */
  {18, 10, 8, 11, 10, 7, 9, 3, 24},    /* Drake */
  {17, 14, 5, 22, 8, 0, 14, 0, 20}};   /* Lancer */
/* Out of reach: how often each jumps in, or steps back to draw a blow, instead of walking up, in a hundred. (Of 200 rounds
 * on WICKED a player who guards nine blows in ten wins 61 in a hundred against the last one, and 74 when all walked up.) */
static const unsigned char feet[ROSTER][2] = {
  {0, 25}, {0, 0}, {12, 8}, {12, 20}, {0, 15}, {28, 5}, {6, 10}, {4, 0}, {6, 14}, {0, 20}};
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
/* `stick` as fighter `p` has to hold it: right in it is toward the other */
static unsigned char ahead_of(unsigned char p, unsigned char stick) {
  unsigned char joy = stick & (BB_UP | BB_DOWN);
  if (stick & BB_LEFT) joy |= BACK(p);
  if (stick & BB_RIGHT) joy |= FWD(p);
  return joy;
}

/* Who stands in for the player in the demo: walks up, guards half the blows and throws its own mix of them. */
static void demo_step(void) {
  static unsigned char rest, joy;
  unsigned char i, jp = 0;
  if (rest) {
    --rest;
  } else {
    rest = 6 + (bb_rnd() & 15);
    i = BB_RIGHT;
    if (fst[1] == ST_ATK && bb_rnd() & 1) {
      i = BB_LEFT;
    } else if (gap <= reach_of(0)) {
      i = ai_draw(mixes[fid[0]], 9, bb_rnd());
      jp = mix_button[i];
      i = mix_stick[i];
    }
    joy = ahead_of(0, i);
  }
  control_fighter(0, joy | jp, jp);
}

BB_FAST_BEGIN
static unsigned char jp, stick, mine;
static signed char r, sharp;
BB_FAST_END
static void ai_step(void) {
  unsigned char i, cross = 0, struck, spent, theirs;
  jp = ai_press;
  stick = 0;
  if (ai_timer) --ai_timer;
  if (!ai_timer || fst[0] == ST_ATK) theirs = reach_of(0) + 8;
  struck = fst[0] == ST_ATK && gap < theirs;
  spent = struck && fatk_age[0] > atk_startup[fatk[0]] + 2;
  if (mode == MODE_TRAIN) {
    ai_joy = jp = 0;
  } else if (!ai_timer || (struck && ai_timer < 6 + (expected >> 4))) {
    ai_timer = ai_think_frames(bout);
    mine = reach_of(1);
    jp = 0;
    sharp = ai_sharp();
    r = pct();
    if (up[1]) {
      jp = BTN_KICK;
    } else if (r < -sharp) {
      /* it hesitates */
    } else if (fst[0] == ST_DIZZY) { /* an open door */
      if (gap <= mine)
        stick = BB_UP, jp = BTN_KICK;
      else
        stick = BB_RIGHT;
    } else if (up[0] && gap <= mine) { /* one that jumps in */
      if (r < 40 + sharp / 2)
        stick = BB_UP, jp = BTN_KICK;
      else
        stick = BB_LEFT;
    } else if (spent && gap <= mine && r < 30 + sharp + (expected >> 2) &&
               r < bb_by_ai(45, 55, 65)) {
      /* Whoever missed or was stopped is open. (When it only guarded, mashers won more rounds the better the AI.) */
      stick = BB_UP | BB_RIGHT, jp = BTN_PUNCH;
    } else if (struck) {
      if (pct() <
          ai_guard_pct(kind_of(0) & (HIT_HEAVY | HIT_KNOCK | HIT_TRICK))) {
        stick = kind_of(0) & HIT_LOW ? BB_LEFT | BB_DOWN : BB_LEFT;
        if (!spent) ai_timer = atk_startup[fatk[0]] + 3 - fatk_age[0];
      } else if (gap <= mine)
        jp = BTN_PUNCH;
      else
        cross = 1;
    } else if (gap > mine) {
      stick = BB_RIGHT;
      if (bout == 0 && gap > 80 && round_timer > ROUND_TIME - 4 * 50)
        stick =
          0; /* the first one lets whoever stays away be for four seconds */
      else if (gap > 115 && r < 20 && fighter(1)->trick[0] == TRK_BOLT)
        jp = BTN_BOTH;
      else if (gap < theirs || r > 90)
        cross = 1;
      else if (gap < 110) {
        i = pct();
        if (i < feet[fid[1]][0])
          jp = BB_UP;
        else if (i >= 100 - feet[fid[1]][1])
          stick = BB_LEFT;
      }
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
        jp = BTN_BOTH, stick = 0;
      } else if (r < 74) {
        jp = BB_UP;
      }
    }
    ai_joy = ahead_of(1, stick);
  }
  ai_press = jp; /* until the next thought: it may be reeling just now */
  control_fighter(1, ai_joy | jp, jp);
  /* A thought is one blow, and up the ladder more and more often a run of them. */
  if (fst[1] == ST_ATK && !fatk_age[1] && pct() >= bout * 40) ai_press = 0;
}

/* ── What moves ── */

static void hit_barrels(unsigned char p) {
  unsigned char i, dmg = kind_of(p) & (HIT_HEAVY | HIT_TRICK) ? 3 : 2;
  int x = fx[p], ax = x + ahead(p, reach_of(p) * 16), at;

  for (i = 0; i < bonus_n; ++i) {
    at = bar_x[i];
    if (bar_st[i] != 1 || (bb_abs(ax - at) >= 512 && bb_abs(x - at) >= 512))
      continue;
    fhit[p] = 1;
    bb_sfx(SFX_HIT);
    jolt_t = 4;
    if (bar_hp[i] > dmg) {
      bar_hp[i] -= dmg;
      return;
    }
    spark_x = at;
    spark_y = FLOOR_Y - 20;
    spark_ink = BB_YELLOW;
    spark_t = (bb_frames - 1) | 1;
    bar_st[i] = 0;
    --barrels_left;
    points += 100;
    if (++barrels_broken == bonus_n) points += 300 + round_timer / 50 * 10;
    return;
  }
}

static void strike(void) {
  unsigned char trk = fatk_kind[p], age = fatk_age[p] - atk_startup[fatk[p]];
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
    fhit[p] = 1;
    fbon[p] = 1;
    kind = fatk_weak[p];
    fb_weak[p] = kind;
    kind = fsuper[p];
    fb_super[p] = kind;
    fbx[p] = fx[p] + 64 + ahead(p, 256);
    fbvx[p] = ahead(p, 80);
    return;
  }
  if (kind & HIT_LONG) reach += 16;
  if (trk == TRK_QUAKE) { /* felt all over the stage */
    fhit[p] = 1;
    if (up[opp]) return;
  } else if (gap > reach ||
             (fatk[p] == ATK_LPUNCH && fy[opp] < FLOOR_SUB - 160)) {
    if (!age && !yelled[p]) bb_sfx(SFX_SWISH);
    return;
  }
  if (trk == TRK_FLURRY) {
    if (++fflurry_n[p] == 6) kind |= HIT_KNOCK;
  } else {
    fhit[p] = 1;
  }
  /* The same blow within three frames of each other: they meet in the air. (The tricks and the throw do not.) */
  if (fst[opp] == ST_ATK && fatk[opp] == fatk[p] && fatk[p] <= ATK_UPPER &&
      !fhit[opp] && (unsigned char)(fatk_age[opp] - fatk_age[p] + 3) < 7) {
    fhit[opp] = 1;
    shout("  CLASH!  ");
    bb_sfx(SFX_BLOCK);
    light(p, opp);
    apply_knockback(p, opp, PUSH);
    apply_knockback(opp, p, PUSH);
    gain_spirit(0, 12);
    gain_spirit(1, 12);
    return;
  }
  deal_hit(p, opp, fbase_dmg[p], kind);
}

/* On through the air, and down to the floor */
static void move(void) {
  h = fy[p];
  v = fvy[p];
  fx[p] += fvx[p];
  if (h < FLOOR_SUB || v < 0) {
    h += v;
    v += gravity;
    if (h >= FLOOR_SUB) {
      h = FLOOR_SUB;
      v = fvx[p] = 0;
      lofted[p] = 0;
      if (fst[p] == ST_DOWN && ftimer[p] < 18) ftimer[p] = 18; /* to lie */
      if (fst[p] == ST_ATK && fatk[p] >= ATK_JPUNCH && fatk[p] <= ATK_FLYKICK)
        set_state(p, ST_IDLE, 0);
    }
    fy[p] = h;
    fvy[p] = v;
    up[p] = h != FLOOR_SUB;
  }
  keep_on_stage(p);
}

static void update_fighter(unsigned char who) {
  unsigned char k;
  p = who;
  opp = p ^ 1;
  for (i = p; i < TIMERS; i += 2) {
    k = fresh[i];
    if (k) fresh[i] = k - 1;
  }
  if (recent_dmg[p] && ++recent_dec[p] >= 12) {
    recent_dec[p] = 0;
    --recent_dmg[p];
  }
  move();
  if (fst[p] == ST_ATK) strike();
}

static void update_projectiles(void) {
  int bolt;
  if (fbon[0] && fbon[1] && bb_abs(fbx[0] - fbx[1]) < 256) {
    p = fb_super[0] ^ fb_super[1]; /* a super's breaks the other and flies on */
    fbon[0] = p & fb_super[0];
    fbon[1] = p & fb_super[1];
    bb_sfx(SFX_BLOCK);
  }

  for (p = 0; p < 2; ++p) {
    opp = p ^ 1;
    if (fst[p] == ST_ATK && fatk_kind[p] == TRK_NUNCHAKU) /* they whirl */
      effect(SPR_NUNCHAKU + (bb_frames >> 1 & 1), fx[p] + ahead(p, 36 * 16),
             (fy[p] >> 4) - 52, BB_WHITE);
    if (fbon[p]) {
      bolt = fbx[p] + fbvx[p]; /* (at hand: each fbx[p] is 20 bytes) */
      fbx[p] = bolt;
      if ((unsigned int)(bolt - STAGE_LEFT + 768) > STAGE_W + 1536)
        fbon[p] = 0; /* out on either side */
      if (bb_abs(bolt - fx[opp]) < 320 && fy[opp] > FLOOR_SUB - 320) {
        fbon[p] = 0;
        bolt_hits = 1;
        deal_hit(p, opp, fb_super[p] ? 32 : 16,
                 fb_weak[p] ? HIT_TRICK | HIT_WEAK : HIT_TRICK);
        bolt_hits = 0;
        continue;
      }
      i = fb_super[p] ? BB_CYAN : BB_YELLOW;
      if (fid[p] != F_MACK) { /* (and its mirror image) */
        effect(SPR_FIREBALL + (bb_frames >> 2 & 1), bolt, FLOOR_Y - 29, i);
      } else { /* a friend drives by, in a car alike at both ends */
        effect(SPR_CAR_HALF, bolt - 384, FLOOR_Y - 11, i);
        effect(SPR_CAR_HALF_TURNED, bolt + 384, FLOOR_Y - 11, i);
      }
    }
  }
}

/* The apple comes, in the background's own characters as all the sprites are taken; or goes, and the floor is back. */
static void turn_fruit(void) {
  static const unsigned char floor[4] = {226, 226, 229, 228};
  fruit_on ^= 1;
  for (i = 0; i < 4; ++i)
    bb_set_tile(19 + (i & 1), 18 + (i >> 1), /* (FRUIT_X) */
                fruit_on ? TILE_APPLE + i : floor[i]);
}

static void update_fruit(void) {
  /* better ones up the ladder */
  static const unsigned char worth[8] = {1, 3, 5, 7, 10, 20, 30, 50};
  unsigned char kind = (bout * 3 + rounds_won + rounds_lost) & 7;
  unsigned char p, full;
  if (!fruit_spawned && round_timer && round_timer <= FRUIT_AT) {
    fruit_spawned = 1;
    fruit_t = FRUIT_LIFE;
    turn_fruit();
  }
  if (!fruit_on) return;
  if (--fruit_t == 0) turn_fruit();
  for (p = 0; p < 2; ++p) {
    if (bb_abs(fx[p] - FRUIT_X) >= 128 || up[p]) continue;
    full = fighter(p)->hp;
    fhp[p] += full / 8;
    if (fhp[p] > full) fhp[p] = full;
    if (p == 0) points += worth[kind] * 10;
    turn_fruit();
    bb_sfx(SFX_BLOCK);
    draw_hud();
    return;
  }
}

static void update_bonus(void) {
  int x;
  --round_timer;
  if (bar_drop_t) --bar_drop_t;

  for (i = 0; i < bonus_n; ++i) {
    if (bar_st[i] == 2 && bar_drop_t == 0 && barrels_left != 5) {
      bar_st[i] = 1;
      bar_drop_t = 75;
    }
    x = bar_x[i];
    h = bar_y[i];
    if (bonus_n == CAR) { /* what is wrecked sags, and is dark */
      effect(SPR_CAR_BACK + i, x - 192, (h >> 4) - (bar_st[i] ? 20 : 14),
             !bar_st[i]       ? BB_DARKGREY
             : bar_hp[i] < 10 ? BB_ORANGE
                              : BB_CYAN);
      continue;
    }
    if (bar_st[i] != 1) continue;
    if (h < FLOOR_SUB + 256) {
      v = bar_vy[i] + 4;
      bar_vy[i] = v;
      h += v;
      if (h > FLOOR_SUB + 256) h = FLOOR_SUB + 256;
      bar_y[i] = h;
    } else if (bonus_n == 10) { /* the falling ones roll on */
      x -= 32;
      bar_x[i] = x;
      if (x < STAGE_LEFT - 128) {
        bar_st[i] = 0;
        --barrels_left;
      }
    }
    effect(SPR_BARREL, x - 192, (h >> 4) - 20, BB_ORANGE);
  }

  if (round_timer == 0 || barrels_left == 0) {
    bonus_n = 0;
    ++bout;
    start_fight();
  }
}

/* ── The fighters' pictures ── */

/* All sprites are twice as big. A fighter is four: its black outline in two halves, then the colours under them; who
 * strikes is in front of the other (sprites 0 to 3). All 29 halves of both are unpacked before a fight into the sprites'
 * memory, so a fighter takes a pose at once. Each half has two images after the project's own, its outline's and its
 * colours', and looks one way: to look the other it is turned into the pair that is spare, which is then its own. */
BB_SPARE_BEGIN
static unsigned char pair[2 * HALVES], looks[2 * HALVES], spare[2];
static unsigned char got[2], in_id[2]; /* how many a fighter has, and whose */
static BBPicture next[2];
static const signed char *dx_of[2];

#define FALLEN 24                /* frames of a fall */
static unsigned char falling[2]; /* how far it is */
static int shown_x[2];           /* in pixels: it catches up with fx */
static unsigned char was_x[2];
static signed char lean[2];
static unsigned int pose_of[2];
static unsigned char left_of[2];
static unsigned char strikes; /* the one in front */
static unsigned char shakes;  /* the one hit: + 1, while both stand still */
BB_SPARE_END

static void make_mirrors(void) {
  unsigned char i = 0, k;
  memset(mirror, 0, sizeof mirror);
  do {
    for (k = 0; k < 8; ++k)
      if (i & 1 << k) {
        mirror[0][i] |= 128 >> k;
        mirror[1][i] |= k & 1 ? 256 >> k : 64 >> k;
      }
  } while (++i);
  /* and the pictures that are seen from both sides, each into an empty one */
  bb_spr_turn(SPR_FIREBALL_TURNED, SPR_FIREBALL, mirror[1]);
  bb_spr_turn(SPR_NUNCHAKU_TURNED, SPR_NUNCHAKU, mirror[0]);
  bb_spr_turn(SPR_CAR_HALF_TURNED, SPR_CAR_HALF, mirror[1]);
}

BB_FAST_BEGIN /* of load_half() and of place_fighter() */
  static unsigned char half,
  ink;
static unsigned char q, slot, top, legs, img, left, y, k;
static signed char a, b, step;
static int x, at;
BB_FAST_END
/* The next half of the fighter with the fewest, in two drawings: unpacked, then with its contour into the sprites' memory.
 * (All at once, a quick tap in the choice was missed.) Returns 0 if both have theirs. */
static unsigned char load_half(void) {
  static unsigned char part, who;
  const FighterDef *f;
  for (p = 0; p < 2; ++p)
    if (in_id[p] != fid[p]) {
      in_id[p] = fid[p];
      got[p] = 0;
      if (p == who) part = 0;
      for (half = 0; half < 4; ++half)
        bb_spr_hide(p * 4 + half); /* its pictures go */
      dx_of[p] = half_dx[fid[p]];
      spare[p] = SPR_COUNT + (HALVES + 1) * 2 * p + HALVES * 2;
    }
  if (!part) who = got[1] < got[0];
  p = who;
  half = got[p];
  if (half == HALVES) return 0;
  img = SPR_COUNT + half * 2;
  if (p) img += (HALVES + 1) * 2;
  part ^= 1;
  if (part) {
    /* (they come in three drawings) */
    if (half == H_STAND || half == H_HURT || half == H_HIKICK) {
      next[p].at =
        bb_pictures[(unsigned char)(PIC_RYUKA_STAND_TOP + fid[p] * 3 +
                                    (half >= H_HURT) + (half >= H_HIKICK))];
      next[p].bits = 0;
    }
    bb_picture(&next[p], 0);
    memcpy(lines, bb_picture_rows, 63);
    bb_picture(&next[p], 1);
  } else {
    f = fighter(p);
    ink = (p && shadow == 1     ? BB_DARKGREY
           : dx_of[p][half] & 1 ? BB_BLUE /* (MACK's trousers) */
                                : f->col) |
          BB_MULTI;
    bb_spr_load(img + 1, bb_picture_rows, p ? mirror[1] : 0, ink);
    bb_picture_edge(lines);
    bb_spr_load(img, lines, p ? mirror[0] : 0, BB_BLACK);
    got[p] = half + 1;
    if (p) half += HALVES;
    pair[half] = img;
    looks[half] = p;
  }
  return 1;
}

/* Where the images of a fighter's half are, when it looks that way */
static unsigned char look(unsigned char who, unsigned char half,
                          unsigned char left) {
  static unsigned char i, img;
  i = half;
  if (who) i += HALVES;
  if (looks[i] != left) {
    img = spare[who];
    bb_spr_turn(img, pair[i], mirror[0]);
    bb_spr_turn(img + 1, pair[i] + 1, mirror[1]);
    spare[who] = pair[i];
    pair[i] = img;
    looks[i] = left;
  }
  return pair[i];
}

static unsigned char turned; /* the picked pose has its back to the other */

/* A knockout is seen at half the speed, until who fell is down. Is this frame one left out? */
static unsigned char slowed(void) {
  return gstate == GS_ROUND_END && round_timer && gtimer > 60 && gtimer & 1;
}

/* The legs of one who walks: a step is 32 pixels, in four */
static const unsigned char steps[4] = {H_STAND_LEGS, H_WALK_LEGS, H_STRIDE_LEGS,
                                       H_WALK_LEGS};

static unsigned int attack_pose(void) {
  static const unsigned int of_attack[ATK_TRICK1] = {
    POSE_STAND,   POSE_PUNCH, POSE_KICK,   POSE_HARD,   POSE_HIKICK,
    POSE_SWEEP,   POSE_UPPER, POSE_UPPER,  POSE_JPUNCH, POSE_FLYKICK,
    POSE_FLYKICK, POSE_HOOK,  POSE_HIKICK, POSE_HIKICK};
  static const unsigned int of_trick[TRICKS] = {
    POSE_STAND, POSE_PUNCH,  POSE_UPPER,   POSE_GUARD, POSE_CHARGE,
    POSE_HOOK,  POSE_CROUCH, POSE_FLYKICK, POSE_PUNCH, POSE_SWEEP,
    POSE_STEP,  POSE_HARD,   POSE_HOOK,    POSE_PUNCH};
  unsigned char atk = fatk[p], age = fatk_age[p] + 1, begun;
  unsigned int pose;
  if (atk < ATK_TRICK1) {
    pose = of_attack[atk];
    if (swing[p]) { /* each in turn: the other arm, the kick another way */
      if (pose == POSE_PUNCH) pose = POSE_HARD;
      if (pose == POSE_KICK) pose = POSE(H_KNEE, H_KICK_LEGS);
      if (pose == POSE_HIKICK) pose = POSE(H_FLYKICK, H_HIKICK_LEGS);
    }
  } else {
    pose = of_trick[fatk_kind[p]];
    if (fatk_kind[p] == TRK_FLURRY || fatk_kind[p] == TRK_NUNCHAKU)
      return age & 8 ? POSE_HARD : age & 4 ? POSE_PUNCH : POSE_STEP;
  }
  begun = age >= atk_startup[atk];
  if (begun && ftimer[p] > 4) /* (the charge runs) */
    return pose == POSE_CHARGE && age & 4 ? POSE(H_SWEEP, H_WALK_LEGS) : pose;
  /* a round kick comes up through a low one */
  if (!begun && age + 3 >= atk_startup[atk] &&
      (atk == ATK_ROUNDHOUSE || atk == ATK_SPINKICK))
    return POSE_KICK;
  /* It draws back first, and again after. */
  turned = atk == ATK_SPINKICK && !begun;
  if (up[p]) return POSE_JUMP;
  if (pose == POSE_SWEEP || pose == POSE_UPPER) return POSE_CROUCH;
  return (unsigned char)((unsigned char)pose - H_KICK_LEGS) < 7 ? POSE_KNEE
                                                                : POSE_STEP;
}

static unsigned int pick_pose(unsigned char who) {
  static const unsigned int of_state[] = {
    POSE_STAND, POSE_GUARD, POSE_CROUCH, POSE_CROUCH, POSE_PUNCH,
    POSE_HURT,  POSE_DOWN,  POSE_HURT,   POSE_HURT,   POSE_STEP};
  unsigned char x, moved, st;
  unsigned int pose;
  p = who;
  x = fx[p] >> 4;
  moved = x != was_x[p];
  st = fst[p];
  was_x[p] = x;
  turned = 0;
  if (fhp[p] == 0 || st == ST_DOWN || (up[p] && st == ST_HURT)) {
    if (up[p]) { /* sent up bent back, it comes down on its back */
      falling[p] = FALLEN - 2;
      return fvy[p] < 0 ? POSE_HURT : POSE_FALL;
    }
    if (falling[p] < FALLEN && !slowed()) {
      ++falling[p];
      if (swept[p] && falling[p] < FALLEN) ++falling[p]; /* just drops */
    }
    if (fhp[p] && ftimer[p] < 9) {
      falling[p] = 0;
      return POSE_CROUCH;
    }
    if (falling[p] < (swept[p] || LIFTED(p) ? 3 : 7)) return POSE_HURT;
    if (falling[p] < FALLEN - 3) return POSE_FALL;
    if (falling[p] == FALLEN - 3 && LIFTED(p)) {
      jolt_t = 6;
      bb_sfx(SFX_CRASH);
    }
    return POSE_DOWN;
  }
  falling[p] = 0;
  if (st == ST_ATK) return attack_pose();
  if (st == ST_IDLE) {
    if ((gstate == GS_ROUND_END || gstate == GS_CHAMPION) &&
        fhp[p] > fhp[p ^ 1])
      return POSE_WIN;
    if (up[p]) /* long legs, tucked up at the top, and down to the floor */
      return fvy[p] < -40  ? POSE(H_GUARD, H_KNEE_LEGS)
             : fvy[p] < 50 ? POSE_JUMP
                           : POSE_GUARD;
    if (squat_t[p]) return POSE_CROUCH;
  }
  if (st ==
      ST_HURT) { /* bent over what hit its middle, or the head thrown back */
    if (swept[p]) return POSE_CROUCH;
    if (ftimer[p] > 8) return POSE(H_HURT, H_STRIDE_LEGS);
  }
  pose = of_state[st];
  if (st == ST_DIZZY) /* staggers */
    return (bb_frames & 32 ? pose & 0xff00 : POSE(H_STAND, 0)) |
           steps[(unsigned char)bb_frames >> 4 & 3];
  if (moved && st <= ST_GUARD) pose = (pose & 0xff00) | steps[x >> 3 & 3];
  return pose;
}

/* How slowly each one sways: the heavy ones breathe, the quick ones bounce */
static const unsigned char sway[] = {4, 5, 4, 3, 5, 3, 4, 5, 3, 4};

/* Draw a fighter in its pose; `outline` has a bit for each half of it. */
static void place_fighter(unsigned char who, unsigned char outline) {
  q = who;
  top = pose_of[q] >> 8;
  legs = pose_of[q];
  if (top >= got[q] || legs >= got[q]) { /* not there yet */
    top = H_STAND;
    legs = H_STAND_LEGS;
  }
  slot = q == strikes ? 0 : 4;
  if (got[q] <= H_STAND_LEGS) return;
  a = dx_of[q][top] & ~1;
  b = dx_of[q][legs] & ~1;
  /* A push is a slide, not a jump. */
  x = fx[q] >> 4;
  at = x - shown_x[q];
  if (at > 2 && at < 40)
    x = shown_x[q] + (at >> 1);
  else if (at < -2 && at > -40)
    x = shown_x[q] - (-at >> 1);
  shown_x[q] = x;
  y = fy[q] >> 4;
  if (q + 1 == shakes) x += bb_frames & 1 ? 2 : -2;
  if (jolt_t & 1) x += jolt_t;
  step = 0;
  if (falling[q]) { /* in an arc about its hips, not where it stood */
    k = FALLEN - falling[q];
    if (top == H_FALL) y -= up[q] ? (FLOOR_Y - y) >> 1 : k;
    if (!up[q] && !swept[q]) y -= falling[q] * k >> 2;
    if (LIFTED(q) && k > 8) { /* thrown: up over the other's head first */
      k = (k - 8) * 2;
      x += left_of[q] ? -k : k;
    }
  } else if (fst[q] == ST_ATK && top >= H_PUNCH && legs != H_KNEE_LEGS) {
    if (legs == H_FLYKICK_LEGS && !up[q]) { /* the leap: off the floor */
      k = ftimer[q];
      if (k > fatk_age[q]) k = fatk_age[q];
      y -= k;
    }
    /* a blow is a step to where fist or foot, at the edge of its picture, meets the other: one out of reach is short */
    step = 16;
    if (gap <= reach_of(q))
      step = gap - 34 - (a > b ? a : b);
    else if (!(kind_of(q) & HIT_LONG))
      step = 6;
    if (step > 16) step = 16;
  }
  lean[q] = step = (lean[q] + step * 3) / 4;
  a += step;
  b += step;
  left = left_of[q];
  if (left) {
    a = -a;
    b = -b;
  }
  at = x + a;
  if (top == H_FALL || top == H_DOWN) { /* side by side */
    k = top;
    if (left) top = legs, legs = k;
    at -= 24;
    if (at < 0) at = 0; /* (all of it in the picture) */
    if (at > 320 - 96) at = 320 - 96;
    y -= 6;
    b = at + 48 - x;
  } else {
    y -= 48;
  }
  k = 0;
  if (top <= H_GUARD) { /* each sways at a pace of their own, over still legs */
    k = sway[fid[q]];
    step = weary(q);
    if (step) k = 2; /* panting, whoever it is */
    k = (unsigned char)((unsigned char)bb_frames + slot * 8) >> k & 3;
    at += k >> 1;
    k = ((k + 1) >> 1 & 1) << step;
    if (fid[q] == F_DRAKE) y -= k << 1; /* light on the toes */
  }
  img = look(q, top, left);
  if (outline & 1) bb_spr(slot, img, at, y + k);
  bb_spr(slot + 2, img + 1, at, y + k);
  at = x + b;
  if (top < H_FALL || top > H_DOWN_LEGS) y += 42;
  img = look(q, legs, left);
  if (outline & 2) bb_spr(slot + 1, img, at, y);
  bb_spr(slot + 3, img + 1, at, y);
}

/* The crowd and the water move in their characters' own pictures: these bytes of theirs (from TILE_HEADS on), turned over again and again, are three of the heads a pixel up, the fan's hands down, and the waves. */
static const unsigned char stir_at[] = {5,   6,   13,  14,  21,  22,  128,
                                        129, 130, 131, 136, 137, 138, 139,
                                        163, 164, 188, 250, 251};
static const unsigned char stir_bits[] = {
  0x94, 0x3C, 0x14, 0x3C, 0x82, 0x10, 0x80, 0x80, 0x40, 0x40,
  0x02, 0x02, 0x01, 0x01, 0xFF, 0xFF, 0x88, 0xFE, 0xFE};
static void stir_crowd(void) {
  static unsigned char rest, wild;
  unsigned char i, k, b;
  unsigned char *to = (unsigned char *)bb_tile_picture(TILE_HEADS);
  if (jolt_t) wild = 50; /* a heavy blow: a second of cheering */
  if (wild) --wild;
  if (rest) {
    --rest;
    return;
  }
  rest = wild ? 5 : 24;
  for (i = 0; i < sizeof stir_at; ++i) {
    k = stir_at[i];
    b = to[k] ^ stir_bits[i];
    to[k] = b;
  }
}

static void draw_fighters(void) {
  static unsigned char border, jolted, lends;
  unsigned char s, taken = 0;

  /* (in the bow they stand still meanwhile; three at once take the four frames that bb_again() makes up for) */
  if (load_half() && gstate == GS_BOW && gtimer < BOW_TIME - 5) {
    load_half();
    load_half();
    return;
  }
  s = 0;
  if (spark_t) {
    i = bb_frames - spark_t;
    s = i < 5; /* a blow lands: all stands still */
    if (i > 6)
      spark_t = 0;
    else
      effect(i < 4 ? SPR_STAR : SPR_STAR_2, spark_x, spark_y,
             i & 1 || spark_ink == BB_CYAN ? spark_ink : BB_WHITE);
  }
  if (!s) {
    shakes = 0;
    pose_both();
  }
  if (fst[0] == ST_ATK)
    strikes = 0;
  else if (fst[1] == ST_ATK)
    strikes = 1;
  for (i = 0; i < 4; ++i) {
    /* An effect borrows the contour of somebody's legs: in turn, so that nobody is without. In the bonus round all are behind. */
    if (gstate == GS_BONUS) {
      s = 4 + i;
      if (i >= effects) bb_spr_hide(s);
    } else {
      s = (i ^ lends) & 1 ? 1 : 5;
    }
    if (i >= effects) continue;
    taken |= s == 1 ? 1 : 2;
    bb_spr(s, effect_img[i], effect_x[i], effect_y[i]);
    bb_spr_color(s, effect_ink[i]);
  }
  effects = 0;
  lends ^= 1;

  stir_crowd();
  if (jolt_t) --jolt_t;
  for (p = 0; p < (gstate == GS_BONUS ? 1 : 2); ++p)
    place_fighter(p, taken & (p == strikes ? 1 : 2) ? 1 : 3);

  if (flash_t) {
    i = --flash_t == 0 ? BB_BLACK : fhp[0] && fhp[1] ? BB_WHITE : BB_RED;
    if (i != border) set_sky(fighter(1)->stage, border = i);
  }
  /* A heavy blow is felt: all below the gauges jumps to the right, 5, 3 and 1 pixels. */
  if (jolt_t != jolted)
    for (i = 1; i < 10; ++i) bb_split_x(i, 8 + (jolt_t & 1 ? jolt_t : 0));
  jolted = jolt_t;
  bb_lights(1); /* (a new stage is seen once all stands there) */
}

/* ── From round to round ── */

static unsigned int best;

/* One's own, against the computer */
static void show_best(void) {
  if (mode != MODE_VS && mode != MODE_DEMO && points > best) best = points;
  if (!best) return;
  say(W_BEST);
  bb_score(19, 9, best, 1, BB_WHITE & day);
}

/* Whose round it was, or how it was won, what it pays, and how it ended */
static void finish_round(void) {
  unsigned char i, w = fhp[1] > fhp[0], full = fighter(w)->hp;
  unsigned int time = round_timer / 50 * 10, vital;
  bb_sfx(SFX_KO);
  if (!w) ++rounds_won;
  if (fhp[1] >= fhp[0]) ++rounds_lost;
  for (i = 8; i < (w ? 9 : 10); ++i)
    bb_text(9, i, "                      ", BB_WHITE);
  if (round_timer)
    big("K.O.", 13, 4);
  else
    big("TIME UP", 6, 4);
  if (fhp[0] == fhp[1]) {
    say(W_DRAW);
  } else if (fhp[w] == full) {
    say(W_PERFECT);
  } else if (fhp[w] * 10 <= full) {
    say(W_GREAT);
  } else {
    say(W_WINNER);
    bb_text(21, 8, fighter(w)->name, BB_WHITE & day);
  }
  if (fhp[0] > fhp[1]) {
    vital = fhp[0] == full ? 700 : fhp[0] * 2 >= full ? 150 : 50;
    points += 200 + time + vital;
    say(W_TIME);
    bb_score(14, 9, time, 1, BB_WHITE & day);
    say(W_VITAL);
    bb_score(26, 9, vital, 1, BB_WHITE & day);
  }
  draw_hud();
  draw_plate();
  gstate = GS_ROUND_END;
  gtimer = 110;
}

/* The ladder is won: the champion at home, fist in the air, and the last one beaten bows. */
static void crown(void) {
  gstate = GS_CHAMPION;
  gtimer =
    shadow || continue_ease ? OVER_TIME + 150 : 200; /* (or the shadow comes) */
  place_fighters(STAGE_LEFT + 1100, STAGE_RIGHT - 1100);
  fhp[1] = 1;
  fst[1] = ST_CROUCH;
  setup_stage(fighter(0)->stage);
  big("CHAMPION", 4, 4);
  say(continue_ease ? W_SINCE : W_PURE);
  if (gtimer > 200) tip(TIP_PRESS_FIRE);
  show_best();
}

static void game_over(void) {
  gstate = GS_GAMEOVER;
  gtimer = OVER_TIME;
  draw_sky();
  big("GAME OVER", 2, 4);
  tip(TIP_PRESS_FIRE);
  show_best();
  if (mode == MODE_SURVIVE) show_beaten();
}

/* One round each, on one bar: a round won gives a tenth of it back, and more for being quick. */
static void next_survivor(void) {
  unsigned int full = fighter(0)->hp,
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

static void enter_title(void);

static void next_round(void) {
  if (mode == MODE_DEMO) {
    enter_title();
  } else if (mode == MODE_SURVIVE) {
    next_survivor();
  } else if (rounds_won < 2 && rounds_lost < 2) {
    start_round();
  } else if (mode == MODE_VS) {
    gstate = GS_GAMEOVER;
    gtimer = OVER_TIME;
    tip(TIP_PRESS_FIRE);
  } else if (shadow == 1) { /* champion whoever wins */
    shadow = 2;
    crown();
  } else if (rounds_won < rounds_lost) {
    gstate = GS_CONTINUE;
    gtimer = CONT_TIME;
    say(W_CONTINUE);
  } else if (bout + 1 == LADDER_LEN) {
    crown();
  } else if (bout == 1) {
    start_bonus(5);
  } else if (bout == 3) {
    start_bonus(10);
  } else if (bout == 5) {
    start_bonus(CAR);
  } else {
    ++bout;
    start_fight();
  }
}

/* ── Title and choice of fighters ── */

/* The docks with the game's name in letters of quarter blocks, 3 by 4 cells each, and room for the menu. */
static void show_title(void) {
  unsigned char x, y;
  day = 255;
  show_room(ROOM_ARENA, ROOM_THE_DOCKS);
  bb_text(15, 3, "          ", BB_WHITE);
  for (y = 12; y < 21; ++y)
    for (x = 9; x < 31; ++x) bb_set_tile(x, y, 32);
  big("BRAWLER", 6, 1);
  bb_lights(1);
}

extern const unsigned char bb_charset_packed[]; /* (gen/assets.c) */

static void enter_title(void) {
  show_title();
  bb_music(SONG_WALKOUT);
  show_best();
  gstate = GS_TITLE;
  gtimer = DEMO_AFTER;
  if (mode == MODE_DEMO) mode = MODE_LADDER;
}

/* All ten in two rows, in the pictures of characters that this screen has no use for */
#define FACE_X(id) (13 + (id) % 5 * 3)
#define FACE_Y(id) ((id) < 5 ? 15 : 17)
static void enter_select(void) {
  show_title();
  say(W_CHOOSE);
  for (i = 0; i < ROSTER; ++i)
    put_face(i, (i < 5 ? TILE_DIGIT : TILE_SOLID - 20) + i * 4, FACE_X(i),
             FACE_Y(i), 0);
  p_confirm[0] = p_confirm[1] = 0;
  gstate = GS_SELECT;
}

/* The arrow of player p beside the face chosen: one from the left, two from the right */
static void point(unsigned char p, unsigned char arrow) {
  bb_set_tile_col(FACE_X(fid[p]) + (p ? 2 : -1), FACE_Y(fid[p]) + p, arrow,
                  p ? BB_WHITE : BB_YELLOW);
}

/* The two who are to fight, sparring at the sides, and their names */
static void title_fighters(void) {
  static const unsigned int show[16] = {
    POSE_STAND, POSE_STAND, POSE_STEP,   POSE_PUNCH, POSE_HARD, POSE_STAND,
    POSE_GUARD, POSE_GUARD, POSE_KNEE,   POSE_KICK,  POSE_KNEE, POSE_HIKICK,
    POSE_STAND, POSE_STAND, POSE_CROUCH, POSE_UPPER};
  static unsigned char p, turn;
  /* (fewer drawings meanwhile, so that no push of the stick is missed) */
  if (load_half() && ++turn & 3) return;
  p ^= 1; /* one each frame */
  left_of[p] = p;
  pose_of[p] = show[(((unsigned char)bb_frames >> 4) + p * 5) & 15];
  fx[p] = p ? 252 * 16 : 20 * 16;
  shown_x[p] = fx[p] >> 4;
  fy[p] = FLOOR_SUB;
  falling[p] = lean[p] = 0;
  strikes = 0;
  place_fighter(p, 3);
  bb_text(p ? 31 : 3, 22, fighter(p)->name,
          gstate == GS_SELECT && p_confirm[p] ? BB_YELLOW : BB_WHITE);
}

static void step_title(void) {
  static const char names[MODES][11] = {"1P LADDER ", "2P VERSUS ",
                                        " TRAINING ", " SURVIVAL "};
  static unsigned char i;
  if (bb_btnp(BB_UP | BB_DOWN)) {
    mode = (mode + (bb_btnp(BB_UP) ? MODES - 1 : 1)) & (MODES - 1);
    bb_sfx(SFX_HIT);
  }
  bb_ai_choice(12);
  fid[1] = rival();
  /* One each time: with all four, a quick tap is missed. */
  i = (i + 1) & (MODES - 1);
  bb_text(15, 14 + i * 2, names[i], mode == i ? BB_YELLOW : BB_WHITE);
  bb_text(15, 22, bb_frames & 32 ? "PRESS FIRE" : "          ", BB_WHITE);
  title_fighters();
  if (bb_joy_now) gtimer = DEMO_AFTER;
  if (waited()) { /* any two of them, half way up the ladder */
    mode = MODE_DEMO;
    bout = 4;
    points = spirit[0] = 0;
    fid[0] = bb_rnd() % ROSTER;
    fid[1] = beside(fid[0], 1 + bb_rnd() % (ROSTER - 1));
    start_fight();
  }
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
  i = 0; /* how far on */
  if (jp & BB_LEFT) i = ROSTER - 1;
  if (jp & BB_RIGHT) i = 1;
  if (jp & (BB_UP | BB_DOWN)) i = 5;
  opp = p ^ 1;
  for (;;) { /* past whoever is taken */
    if (i) {
      point(p, 32);
      fid[p] = beside(fid[p], i);
    }
    if (!p_confirm[opp] || fid[p] != fid[opp]) break;
    if (i != ROSTER - 1) i = 1;
  }
  if (jp & BB_FIRE) p_confirm[p] = 1;
  point(p, p ? 60 : 62);
}

static void step_select(void) {
  choose(0);
  if (mode == MODE_VS)
    choose(1);
  else
    fid[1] = rival();
  title_fighters();
  if (!p_confirm[0] || (mode == MODE_VS && !p_confirm[1])) return;
  bb_lights(0); /* (the faces were in the characters') */
  bb_unpack((unsigned char *)bb_tile_picture(0), bb_charset_packed, 2048);
  start_ladder();
  start_fight();
}

static void step_fight(void) {
  gap = bb_abs(fx[0] - fx[1]) >> 4;
  if (!up[0] && fst[0] != ST_ATK) facing[0] = fx[0] > fx[1];
  if (!up[1] && fst[1] != ST_ATK) facing[1] = fx[1] > fx[0];

  if (mode == MODE_DEMO)
    demo_step();
  else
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

  if (shout_t && !--shout_t) show_name();
  if (mode == MODE_TRAIN) { /* no clock; the ladder follows the last lesson */
    if (taught != train_done) show_lesson();
    if (train_done == 15 && ++train_end_t > 125) {
      mode = MODE_LADDER;
      start_ladder();
      start_fight();
    }
    return;
  }
  if (++second == 50) {
    second = 0;
    draw_clock();
  }
  if (round_timer) --round_timer;
  if (fhp[0] == 0 || fhp[1] == 0 || round_timer == 0) finish_round();
}

int main(void) {
  unsigned char p;
  bb_init();
  for (p = 0; p < 8; ++p) bb_spr_size(p, 1, 1);
  make_mirrors();
  in_id[0] = in_id[1] = ROSTER; /* none yet */
  enter_title();

  for (;;) {
    bb_frame();
    if (mode == MODE_DEMO) {
      if (bb_joy_now) { /* (with the stage back in its place and colours) */
        jolt_t = 0;
        flash_t = 1;
        draw_fighters();
        enter_title();
        continue; /* (it chooses nothing there) */
      }
    } else if (mode != MODE_VS && (gstate == GS_FIGHT || gstate == GS_BOW) &&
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
      do {
        if (gtimer == 35) {
          while (load_half()); /* nobody fights half unpacked */
          draw_sky();
          big("FIGHT!", 8, 4);
        }
        if (waited()) {
          draw_sky();
          gstate = GS_FIGHT;
        }
      } while (gstate == GS_BOW && bb_again());
      break;
    case GS_FIGHT:
      do step_fight();
      while (gstate == GS_FIGHT && bb_again());
      draw_fighters();
      break;
    case GS_ROUND_END: /* the last blow is brought to its end, and who fell comes down */
      do {
        if (!slowed())
          for (p = 0; p < 2; ++p) {
            control_fighter(p, 0, 0);
            move();
          }
        if (waited()) next_round();
      } while (gstate == GS_ROUND_END && bb_again());
      if (gstate == GS_ROUND_END) draw_fighters();
      break;
    case GS_BONUS:
      do {
        facing[0] = effects = 0;
        control_fighter(0, STICK(0), PRESSED(0));
        update_fighter(0);
        update_bonus();
      } while (gstate == GS_BONUS && bb_again());
      draw_fighters();
      if ((bb_frames & 15) == 0) draw_hud(), draw_clock();
      break;
    case GS_CONTINUE:
      bb_num(28, 8, (gtimer + 49) / 50, 2, BB_WHITE & day);
      /* a press counts after 0.8 s: not one still meant for a punch */
      if (gtimer < CONT_TIME - 40 && bb_btnp1(BB_FIRE)) {
        show_best();
        points = 0;
        if (continue_ease < 3) ++continue_ease;
        start_fight();
      } else if (waited()) {
        game_over();
      }
      break;
    case GS_CHALLENGER:
      draw_fighters();
      if (!waited()) break;
      shadow = 0;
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
      if (waited() || (gtimer < OVER_TIME - 50 && bb_btnp(BB_FIRE)))
        enter_title();
    }
  }
}
BB_SPARE_END
