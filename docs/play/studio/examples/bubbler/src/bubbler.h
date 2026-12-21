/* bubbler.h - shared definitions for Bubbler (C64, cc65 C89). */
#ifndef BUBBLER_H
#define BUBBLER_H

#include "bb.h"
#include "assets.h"

/* Room geometry: 26x24 tiles, centered on the 40x25 C64 screen (row 0 = HUD). */
#define ROOM_W  26
#define ROOM_H  24
#define ROOM_OX 7
#define ROOM_OY 1

/* Fixed-point tile coordinates: 1 tile = 512 units (1 pixel = 64 units). */
#define TILE    512
#define TSHIFT  9
#define PXSHIFT 6
#define NEAR_TILE(a, b)                                                        \
  ((unsigned int)((a) - (b) + (TILE - 1)) < (unsigned int)(2 * TILE - 1))
#define TO_SX_U8(x)                                                            \
  ((unsigned char)((ROOM_OX * 8 - 8) +                                         \
                   (((unsigned char)((unsigned int)(x) >> 8) << 2) |           \
                    ((unsigned char)(x) >> 6))))
#define TO_SY_U8(y)                                                            \
  ((unsigned char)((ROOM_OY * 8 - 13) +                                        \
                   (((unsigned char)((unsigned int)(y) >> 8) << 2) |           \
                    ((unsigned char)(y) >> 6))))

/* Cell types stored in room_raw / room_grid. */
enum {
  C_EMPTY = 0,
  C_PLAT,
  C_SLOPE_L,
  C_SLOPE_R,
  C_TRAP,
  C_PINS,
  C_WTOP,
  C_WATER,
  C_P1,
  C_P2,
  C_WALK,
  C_HOP,
  C_GHOST,
  C_CLEVER
};

/* Game states. */
enum { ST_TITLE = 0, ST_PLAY, ST_CLEAR, ST_CONTINUE, ST_WON };

/* Entity capacities. */
#define MAX_ENEMIES 12
#define MAX_BUBBLES 12
#define MAX_SWEETS  12
#define MAX_SHOTS   6
#define MAX_TRAPS   16
#define MAX_ROUNDS  14

/* Physics (50 Hz, TILE = 512). */
#define RUN_SPD       49
#define WATER_JUMP_VY -243
extern int jump;
extern unsigned char gravity;
extern unsigned char max_fall;
#define SLIDE_SPD 24

/* Timers (in frames at 50 Hz). */
#define BLOW_CD           12
#define BUB_FLY_FRAMES    18
#define BUB_FLY_SPD       102
#define BUB_RISE_EMPTY    19
#define BUB_RISE_CAUGHT   26
#define BUB_DRIFT_SPD     18
#define BUB_EMPTY_LIFE    450
#define SWEET_LIFE        450
#define TRAP_SHAKE_FRAMES 32
#define TRAP_OPEN_FRAMES  125
#define PIN_CYCLE         225
#define PIN_SHOW_AT       120
#define PIN_UP_AT         163
#define PIN_DOWN_AT       217
#define HAT_INVULN        90
#define DYING_FRAMES      70
#define RESPAWN_INVULN    175
#define CLEAR_FRAMES      250
#define CONT_FRAMES       450
#define CROUCH_FRAMES     10
#define WINDUP_FRAMES     30
#define TEASE_FRAMES      50
#define FLEE_FRAMES       50
#define GASP_FRAMES       40
#define DANCE_FRAMES      225

/* Monster kinds. */
enum { E_NONE = 0, E_WALK, E_HOP, E_GHOST, E_CLEVER };

/* Monster moods & actions. */
enum { MOOD_NONE = 0, MOOD_CHEEKY, MOOD_SLEEPER };
enum {
  ACT_NORMAL = 0,
  ACT_CROUCH,
  ACT_WINDUP,
  ACT_TEASE,
  ACT_FLEE,
  ACT_SLEEP,
  ACT_GASP,
  ACT_DANCE
};

/* Bubble states. */
enum { B_NONE = 0, B_FLY, B_FLOAT, B_CAUGHT };

/* Shot kinds. */
enum { SH_NONE = 0, SH_ROCK, SH_SPARK };

/* main.c */
extern unsigned char gstate;
extern unsigned char round_no;
extern unsigned char tick;
extern unsigned char room_had_monsters;
extern unsigned int clear_timer;
extern unsigned int cont_timer;
extern unsigned int best_score;
extern unsigned int cur_catch_frames, cur_angry_frames, cur_skull_frames;

unsigned char round_pace(unsigned char r);
unsigned int round_catch_frames(unsigned char r);
unsigned int round_angry_frames(unsigned char r);
unsigned int round_skull_frames(unsigned char r);
void add_score(unsigned char p, unsigned int tens);
void draw_hud(void);
void start_round(void);

/* rooms.c */
#define ROOM_STRIDE 32
#ifdef BB_TEST
extern unsigned char room_raw[ROOM_H][ROOM_W];
#endif
extern unsigned char room_grid[ROOM_H][ROOM_STRIDE];
extern unsigned char trap_count;
extern unsigned char trap_row[MAX_TRAPS];
extern unsigned char trap_c0[MAX_TRAPS];
extern unsigned char trap_c1[MAX_TRAPS];
extern unsigned char trap_st[MAX_TRAPS];
extern unsigned int trap_tm[MAX_TRAPS];
extern unsigned int pin_timer;
extern int p1_start_x, p1_start_y;
extern int p2_start_x, p2_start_y;

void room_load(unsigned char r);
void room_update(void);
unsigned char room_is_solid(int col, int row);
unsigned char room_is_water(int col, int row);
void room_trigger_trap(int col, int row);
unsigned char pins_showing(void);
unsigned char pins_up(void);

/* body.c */
extern int bx_, by_, bvy_;
extern unsigned char bground_, bslide_;
void body_fall(void);
unsigned char __fastcall__ body_blocked(int dx);
unsigned char __fastcall__ body_edge(signed char dir);

/* player.c */
extern int px[2], py[2], pvy[2];
extern unsigned char pleft[2], pground[2], pslide[2];
extern unsigned char pactive[2], phearts[2], phat[2];
extern unsigned int pinvul[2], pdying[2], pblowcd[2];
extern unsigned char pstep[2];
extern unsigned int pscore[2];
extern unsigned char player_god;

void player_init(unsigned char p);
void player_spawn(unsigned char p);
void player_hit(unsigned char p);
void player_update(void);

/* bubble.c */
extern unsigned char bstate[MAX_BUBBLES], bub_cap;
extern unsigned char bsx[MAX_BUBBLES], bsy[MAX_BUBBLES];
extern int bx[MAX_BUBBLES], by[MAX_BUBBLES];
extern signed char bdir[MAX_BUBBLES];
extern unsigned int btime[MAX_BUBBLES];
extern unsigned char bmon[MAX_BUBBLES];
extern unsigned char bowner[MAX_BUBBLES];

void bubbles_clear(void);
unsigned char bubble_blow(unsigned char p);
unsigned char bubble_spawn_float(int x, int y, unsigned char mon_kind);
void bubble_pop_chain(unsigned char idx, unsigned char p);
void bubble_update(void);

/* enemies.c */
extern unsigned char ekind[MAX_ENEMIES], enemy_cap, sw_cnt, sh_cnt;
extern unsigned char esx[MAX_ENEMIES], esy[MAX_ENEMIES];
extern int ex[MAX_ENEMIES], ey[MAX_ENEMIES], evy[MAX_ENEMIES];
extern signed char edir[MAX_ENEMIES], edy[MAX_ENEMIES];
extern unsigned char eangry[MAX_ENEMIES], eground[MAX_ENEMIES];
extern unsigned char emood[MAX_ENEMIES], eact[MAX_ENEMIES];
extern unsigned int etime[MAX_ENEMIES], ethrow_cd[MAX_ENEMIES];
extern unsigned char eflee_after[MAX_ENEMIES], ejumped_bub[MAX_ENEMIES];

extern unsigned char sw_on[MAX_SWEETS], sw_tier[MAX_SWEETS];
extern int sw_x[MAX_SWEETS], sw_y[MAX_SWEETS], sw_vy[MAX_SWEETS];
extern unsigned int sw_time[MAX_SWEETS];

extern unsigned char sh_on[MAX_SHOTS];
extern int sh_x[MAX_SHOTS], sh_y[MAX_SHOTS], sh_vx[MAX_SHOTS], sh_vy[MAX_SHOTS];
extern unsigned int sh_time[MAX_SHOTS];

extern unsigned char skull_on;
extern int skull_x, skull_y;
extern unsigned int skull_age;
extern int skull_spd;

extern unsigned int room_timer;
extern unsigned int fastest_spd;

void enemies_clear(void);
unsigned char enemy_add(unsigned char kind, int x, int y);
unsigned char enemies_left(void);
void enemy_on_caught(unsigned char idx);
void sweet_add(int x, int y, unsigned char tier);
unsigned char shot_add(unsigned char kind, int x, int y, int vx, int vy);
void skull_spawn(void);
void enemies_update(void);

#endif
