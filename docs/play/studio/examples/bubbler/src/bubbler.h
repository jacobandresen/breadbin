/* bubbler.h - shared definitions for Bubbler (C64, cc65 C89). */
#ifndef BUBBLER_H
#define BUBBLER_H

#include "bb.h"
#include "assets.h"

#ifdef __CC65__
#pragma codesize(100) /* small rather than quick: the game has to fit */
#endif

/* Room geometry: 26x24 cells of 12 x 8 pixels, over the whole 40x25 C64 screen
 * (row 0 = HUD). */
#define ROOM_W  26
#define ROOM_H  24
#define ROOM_OY 1
/* The character a cell starts in: they start 4 pixels in, 3 to a pair. */
#define CELL_X(c) ((unsigned char)(((c) * 3 + 1) >> 1))
/* From this row of the screen on the sky's two colours change places. */
#define DUSK_ROW 10

/* Fixed-point tile coordinates: 1 tile = 512 units. */
#define TILE   512
#define TSHIFT 9
#define NEAR_TILE(a, b)                                                        \
  ((unsigned int)((a) - (b) + (TILE - 1)) < (unsigned int)(2 * TILE - 1))
/* The cell a coordinate is in: a quick v / TILE. */
#define CELL(v) ((unsigned char)((unsigned int)(v) >> 8) >> 1)
#define RIGHT   ((ROOM_W - 2) * TILE) /* as far as anything goes; left: TILE */

/* Cell types, those one stands on first. The rooms' data has what is after the
 * water in it too: who starts where. */
#define SOLID(cell) ((unsigned char)((cell) - C_PLAT) < 4)
enum {
  C_EMPTY,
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
  C_CLEVER,
  C_OPEN /* an open trapdoor */
};

/* Game states. */
enum { ST_TITLE, ST_PLAY, ST_CLEAR, ST_CONTINUE, ST_WON };

/* Entity capacities. */
#define MAX_ENEMIES 12
#define MAX_BUBBLES 12
#define MAX_SWEETS  12
#define MAX_SHOTS   6
#define MAX_TRAPS   16
#define MAX_ROUNDS  (ROOM_COUNT - 1) /* the rooms in MAP after the title */

/* Physics (50 Hz, TILE = 512). */
#define RUN_SPD       49
#define WATER_JUMP_VY -265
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
#define BUB_WATER_DOWN    47 /* in two frames */
#define BUB_WATER_OUT     58
#define IN_WATER(cell)    ((cell) == C_WATER || (cell) == C_WTOP)
#define BUB_EMPTY_LIFE    100 /* short, as sprites are */
#define SWEET_LIFE        450
#define LETTER_AT         600 /* when the room's own letter comes */
#define LETTER_FLOOR      (22 * TILE)
#define TREAT_INVUL       200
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
#define FLEE_FRAMES       60
#define FLEE_SPD          78 /* a turn */
#define PARTY_HOP         -85
#define GASP_FRAMES       40
#define DANCE_FRAMES      225
#define PLAY_FRAMES       100
#define HOP_REST          bb_by_ai(0, 75, 37) /* in fours; */
#define HOP_REST_GANG bb_by_ai(0, 31, 15) /* when they are up to something */

/* Monster kinds. */
enum { E_NONE, E_WALK, E_HOP, E_GHOST, E_CLEVER };

/* Monster moods & actions. */
enum { MOOD_NONE, MOOD_CHEEKY };
enum {
  ACT_NORMAL,
  ACT_CROUCH,
  ACT_WINDUP,
  ACT_TEASE,
  ACT_FLEE,
  ACT_SLEEP,
  ACT_GASP,
  ACT_DANCE,
  ACT_PLAY,
  ACT_GANG, /* it has a part in a plan */
  ACT_CHEER,
  ACT_SULK
};

/* The stages of a plan (gang.c). */
enum {
  PLAN_NONE,
  PLAN_LOOK,
  PLAN_WHISPER,
  PLAN_SNEAK,
  PLAN_WHISTLE,
  PLAN_RUSH
};

/* Bubble states. */
enum { B_NONE, B_FLY, B_FLOAT, B_CAUGHT };

/* Shot kinds. */
enum { SH_NONE, SH_ROCK, SH_SPARK };

/* main.c */
extern unsigned char gstate, round_no, tick;
extern unsigned int cont_timer;
extern unsigned int catch_frames, angry_frames, skull_frames,
  hurry_frames; /* this round's */
unsigned char round_pace(unsigned char r);
void add_score(unsigned char p, unsigned int tens);
void show_points(int x, int y, unsigned int tens,
                 unsigned char color); /* they rise from there */
void draw_hud(void);
void hearts_for_all(void);
void call_chain(unsigned char n); /* so many went in one pop */
void call_out(const char *s);     /* nine letters in the bar */

/* rooms.c */
#define ROOM_STRIDE 32
#define room_grid   ((unsigned char (*)[ROOM_STRIDE])BB_SPARE_2)
extern int start_x[2], start_y[2];
void room_load(void);
void room_update(void);
void room_trigger_trap(unsigned char col, unsigned char row);
unsigned char pins_up(void);

/* body.c: whatever moves is put here for it, and back */
extern int bx_, by_, bvy_;
extern unsigned char bground_, bslide_;
#define AT_REST                                                                \
  2 /* what bground_ is on a floor; 1: just landed, or on a slope */
#define NOBODY 2
void body_fall(void);
unsigned char __fastcall__ body_push(int dx);
unsigned char __fastcall__ body_edge(signed char dir);
unsigned char body_cell(void);
unsigned char body_dragon(void);

/* player.c */
extern int px[2], py[2], pvy[2];
extern unsigned char pleft[2], pground[2];
extern unsigned char pactive[2], phearts[2], phat[2];
extern unsigned char pinvul[2], pdying[2], pblowcd[2], pstep[2];
extern unsigned int pscore[2];
void player_init(unsigned char p);
void player_spawn(unsigned char p);
void player_hit(unsigned char p);
void player_update(void);

/* bubble.c */
extern unsigned char bstate[MAX_BUBBLES], bub_cap; /* none from bub_cap on */
extern unsigned char flyer; /* one that flies, or MAX_BUBBLES */
extern int bx[MAX_BUBBLES], by[MAX_BUBBLES];
extern signed char bdir[MAX_BUBBLES];
extern unsigned int btime[MAX_BUBBLES];
extern unsigned char bmon[MAX_BUBBLES];
void bubbles_clear(void);
unsigned char bubble_blow(unsigned char p);
void bubble_update(void);

/* enemies.c */
extern unsigned char ekind[MAX_ENEMIES], enemy_cap, sw_cnt, sh_cnt;
extern int ex[MAX_ENEMIES], ey[MAX_ENEMIES];
extern signed char edir[MAX_ENEMIES];
extern unsigned char eangry[MAX_ENEMIES], eact[MAX_ENEMIES],
  eground[MAX_ENEMIES];
extern unsigned char etime[MAX_ENEMIES],
  speed[10]; /* a turn's, by kind, and by kind + 5 when it is angry */
extern unsigned char mi; /* the monster at hand */
extern unsigned char
  turn; /* counts its turns, one every other frame: etime does, too */
extern unsigned char sw_on[MAX_SWEETS], sw_tier[MAX_SWEETS];
extern int sw_x[MAX_SWEETS], sw_y[MAX_SWEETS];
extern unsigned char sh_on[MAX_SHOTS];
extern int sh_x[MAX_SHOTS], sh_y[MAX_SHOTS];
extern unsigned char let_on, letters, treat; /* which floats, how many had */
extern unsigned char let_rest;
extern int let_x, let_y;
extern unsigned char skull_on;
extern int skull_x, skull_y;
void enemies_clear(void);
unsigned char enemy_add(unsigned char kind, int x, int y);
unsigned char enemies_left(void);
void enemy_caught(unsigned char i);
void sweet_add(int x, int y, unsigned char tier);
void letter_add(int from);
unsigned char shot_stopped(void);
void enemies_update(void);
void do_act(unsigned char i, unsigned char act, unsigned char frames);

/* gang.c */
extern unsigned char epart[MAX_ENEMIES], stage, bait;
extern unsigned int gang_t;
void gang_room(void);
void gang_update(void);
void gang_act(void);
void gang_chase(unsigned char v); /* the monster at hand goes to the dragon */
void gang_caught(unsigned char i);
void gang_over(unsigned char mood);

#endif
