/* Bouncer - bricks, a bat and a ball, for the C64.
 * Made with the Breadbin Studio.
 *
 *   joystick left/right  move the bat (two quick taps: dash)      fire or up  serve the ball
 *
 * The rules are blip's (blip-spec's bouncer.spec). Break every brick to clear the level: steel takes two hits, a bomb
 * takes its neighbours along. Bricks broken before the ball is back on the bat pay up to five times. Prizes fall:
 * In the lane behind the wall a bell glides to and fro: each ring before the ball is back on the bat pays more.
 *   W a wide bat   N a narrow one   S a slower ball   M three balls   F fire: through the bricks   L a life
 *
 * The ball's way is an angle and a speed on a field of 480 x 512 units; the field is the screen below
 * its top line, 320 x 184 pixels. */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbgame.h"

#define SLOT_BAT   0 /* 0..2 */
#define SLOT_BALL  3 /* 3..5 */
#define SLOT_PRIZE 6 /* 6 and 7, shared by all the prizes in turn */
#define BALLS      3
#define PRIZES     8

#define LEFT_WALL  0 /* the field in pixels: x 0..319, y 16..199 */
#define RIGHT_WALL 320
#define TOP_WALL   16
#define BOTTOM     200
#define BAT_Y      181 /* the bat's sprite; its top is 2 rows lower */
#define BAT_TOP    183
#define BALL   8 /* the ball is 8x8; its picture is a pixel wider all round */

#define COLS   10
#define ROWS   6
#define BRICKS (COLS * ROWS)
/* the wall is as wide as the screen: a brick is four cells */
#define WALL_CY   3
#define NONE      0xff

#define BAT_W     53 /* widths in pixels */
#define BAT_WIDE  87
#define BAT_THIN  31

#define BELL_LIVE 240 /* the three tiles the bell is made in, wherever it is */
#define BELL_STILL                                                             \
  33 /* rung, it can ring again when this is left of a second */

/* times in frames, 50 a second; speeds in units a second,*/
/* the ball is the only opponent, so its pace is the level of AI: at the serve, and at most */
#define PACE_0       bb_by_ai(210, 240, 270)
#define PACE_MAX     bb_by_ai(360, 420, 465)
#define PACE_BRICK   7
#define PACE_RELIEF  60
#define FLIGHT_MAX   546
#define TAP_FRAMES   14
#define DASH_FRAMES  18
#define PRIZE_FRAMES 400
#define FIRE_FRAMES  250
#define SEEK_FRAMES  250
#define CRUMB_FRAMES 8
#define CRUMBS       8  /* a power of 2 */
#define LABEL_CY     20 /* what a prize does, over the bat */
#define SAVER_FRAMES 500
#define SAVES        2
#define DEAD_FRAMES  60
#define CLEAR_FRAMES 75
#define OFFER_FRAMES 450
#define GRACE_FRAMES 40

enum { TITLE, LAUNCH, PLAY, DEAD, CLEAR, OFFER };
enum { GONE, PLAIN, STEEL, CRACKED, BOMB };

/* A prize's odds in twelfths, and its sprite. */
static const unsigned char prize_kinds[12] = {
  SPR_PICKUP_W, SPR_PICKUP_W, SPR_PICKUP_S, SPR_PICKUP_S,
  SPR_PICKUP_M, SPR_PICKUP_M, SPR_PICKUP_F, SPR_PICKUP_F,
  SPR_PICKUP_N, SPR_PICKUP_N, SPR_PICKUP_N, SPR_PICKUP_L};

/* the game's feel: tune these while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned char bat_speed = 60; /* 16ths of a pixel a frame */
unsigned char prize_speed = 14;

static unsigned char brick[BRICKS];
static unsigned char bricks, chain;

/* The bell: its way there and back (65536ths), its left edge, frames since it rang (down from 50), and its rings since the
 * ball was on the bat. */
static unsigned int bell_way;
static int bell_x;
static unsigned char bell_cx, bell_t, rings;
static unsigned char bells[8][24]; /* its picture, moved on by 0..7 pixels */

/* A ball: where it is in 64ths of a pixel, its way (256ths of a 256th of a turn, 0 up, clockwise) and speed, the same
 * as steps a frame, its curve (how much the way turns in four frames) and how much it has curved since the bat. */
static int ballx[BALLS], bally[BALLS], stepx[BALLS], stepy[BALLS], spin[BALLS];
static unsigned int way[BALLS], speed[BALLS], curved[BALLS];
static unsigned char ballon[BALLS], charged[BALLS];

static int prizex[PRIZES], prizey[PRIZES]; /* 16ths of a pixel down */
static unsigned char prizeon[PRIZES], next_prize;

static int batpos;      /* 16ths of a pixel */
static int batx, bat_v; /* pixels; units a second */
static unsigned char batw, tap_l, tap_r, dash_t, dash_left;
static unsigned int wide_time, slow_time, fire_time, pace;
static unsigned int since_break, in_play, pause;
static unsigned char saved, saves, smash_t; /* SMASH! is up this long */
static unsigned char state, lives, level, label;
static unsigned int score, best; /* in tens */

static void hud(void) {
  bb_purse(score);
  bb_hearts(35, lives, 3, 4, BB_RED);
}

/* ── the wall ─────────────────────────────────────────────────────────── */

/* C64 Trick: the tiles' two shared colours change at every row of the wall, in its bricks' top line, which is black.
 * So a row has a body in any of the 16 colours, a shine, and a shade (0..7) of its own. */
static const unsigned char body[ROWS] = {BB_RED,   BB_ORANGE,    BB_YELLOW,
                                         BB_GREEN, BB_LIGHTBLUE, BB_PURPLE};
static const unsigned char shine[ROWS] = {BB_PINK,       BB_YELLOW, BB_WHITE,
                                          BB_LIGHTGREEN, BB_CYAN,   BB_PINK};
static const unsigned char shade[ROWS] = {BB_BLACK, BB_RED,  BB_RED,
                                          BB_BLACK, BB_BLUE, BB_BLUE};

static void wall_colours(void) {
  unsigned char r;
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 2, BB_BLACK, BB_BLACK);
  for (r = 0; r < ROWS; ++r)
    bb_split_mc(r + 2, WALL_CY + r, BB_BLACK, BB_BLACK, body[r], shine[r]);
  bb_splits_on(ROWS + 2);
}

#define FLOOR(x, y) BB_SPARE[(y) * 40 + (x)] /* the room as it was painted */

/* The four cells of brick i. */
static void four(unsigned char i, unsigned char left, unsigned char middle,
                 unsigned char right, unsigned char colour) {
  unsigned char cx = i % COLS << 2, cy = WALL_CY + i / COLS;
  bb_set_tile_col(cx, cy, left, colour);
  bb_set_tile_col(cx + 1, cy, middle, colour);
  bb_set_tile_col(cx + 2, cy, middle, colour);
  bb_set_tile_col(cx + 3, cy, right, colour);
}

/* Its row's shade, for a multicolour cell. */
#define SHADE(i) (shade[(i) / COLS] + 8)

static void draw_brick(unsigned char i) {
  unsigned char cx = i % COLS << 2, cy = WALL_CY + i / COLS, k = brick[i], n;
  if (k == PLAIN)
    four(i, TILE_BRICK, TILE_BRICK_MIDDLE, TILE_BRICK_RIGHT, SHADE(i));
  else if (k == STEEL || k == CRACKED)
    four(i, TILE_STEEL, k == STEEL ? TILE_STEEL : TILE_CRACKED,
         TILE_STEEL_RIGHT, BB_WHITE);
  else if (k == BOMB)
    four(i, TILE_BOMB, TILE_BOMB, TILE_BOMB_RIGHT, BB_YELLOW);
  else
    for (n = 0; n < 4; ++n, ++cx) bb_set_tile(cx, cy, FLOOR(cx, cy));
}

/* A broken brick crumbles before the floor shows: the last few, in turn. */
static unsigned char crumb[CRUMBS], crumb_t[CRUMBS], next_crumb;

static void crumble(unsigned char i) {
  if (crumb_t[next_crumb]) draw_brick(crumb[next_crumb]);
  crumb[next_crumb] = i;
  crumb_t[next_crumb] = CRUMB_FRAMES;
  next_crumb = (next_crumb + 1) & (CRUMBS - 1);
  four(i, TILE_CRUMB, TILE_CRUMB, TILE_CRUMB, SHADE(i));
}

static void crumbs(void) {
  unsigned char k, i;
  for (k = 0; k < CRUMBS; ++k) {
    if (!crumb_t[k]) continue;
    i = crumb[k];
    if (--crumb_t[k] == 0)
      draw_brick(i);
    else if (crumb_t[k] == CRUMB_FRAMES / 2)
      four(i, TILE_CRUMB_SMALL, TILE_CRUMB_SMALL, TILE_CRUMB_SMALL, SHADE(i));
  }
}

/* Is there a brick at row r, column c of wall `n` (0..7)? */
static unsigned char in_wall(unsigned char n, unsigned char r,
                             unsigned char c) {
  unsigned char off = c < 5 ? 4 - c : c - 5; /* columns from the middle two */
  switch (n) {
  case 0:
    return 1; /* full */
  case 1:
    return !((r + c) & 1); /* checkerboard */
  case 2:
    return off <= 2; /* a block */
  case 3:
    return off <= r; /* a pyramid */
  case 4:
    return c < 2 || c > 7; /* two pillars */
  case 5:
    return !(r & 1); /* stripes */
  case 6:
    return !r || r == ROWS - 1 || !c || c == COLS - 1; /* a frame */
  }
  /* an X: cells less than one from either line */
  n = r * 9 / 5;
  off = r * 9 % 5 ? 1 : 0;
  return c == n || c == n + off || 9 - c == n || 9 - c == n + off;
}

static void build_wall(void) {
  unsigned char i = 0, r, c, n = (level - 1) & 7, bombs = 0, odds = 0;
  if (level >= 4)
    odds = level >= 9
             ? 77
             : (level - 3) * 13; /* steel: 5 in 100 more each level, to 30 */
  bb_room(state == TITLE ? ROOM_TITLE : ROOM_COURT);
  memcpy(BB_SPARE, BB_SCREEN, 1000);
  memset(crumb_t, 0, sizeof crumb_t);
  bricks = 0;
  for (r = 0; r < ROWS; ++r) {
    for (c = 0; c < COLS; ++c, ++i) {
      brick[i] = GONE;
      if (!in_wall(n, r, c)) continue;
      ++bricks;
      brick[i] = PLAIN;
      if (bb_rnd() < odds)
        brick[i] = STEEL;
      else if (level > 1 && bombs < 4 && bb_rnd() < 13) {
        brick[i] = BOMB;
        ++bombs;
      }
      draw_brick(i);
    }
  }
  hud();
  bb_music((unsigned char)((level - 1) % 3));
}

static void add_score(unsigned int tens) {
  score = score > 65535u - tens ? 65535u : score + tens;
}

static void drop_prize(unsigned char i) {
  unsigned char k;
  if (bb_rnd() >= 77) return; /* three in ten */
  for (k = 0; k < PRIZES && prizeon[k]; ++k);
  if (k == PRIZES) return;
  prizeon[k] = prize_kinds[bb_rnd() % 12];
  prizex[k] = i % COLS * 32 + 5;
  prizey[k] = (WALL_CY + i / COLS) * 8 * 16;
}

/* Brick i goes: its points, the ball quicker, perhaps a prize. */
static unsigned int take_brick(unsigned char i) {
  unsigned int tens;
  brick[i] = GONE;
  crumble(i);
  --bricks;
  since_break = 0;
  if (chain < 5) ++chain;
  tens = (unsigned int)(ROWS - i / COLS) * level * chain;
  add_score(tens);
  pace += PACE_BRICK;
  if (pace > PACE_MAX) pace = PACE_MAX;
  drop_prize(i);
  return tens;
}

/* A brick breaks; a bomb takes the eight round it along, and sets off the bombs among them. */
static void break_brick(unsigned char i) {
  static unsigned char bombs[4], n;
  unsigned int tens;
  unsigned char r, c, j, r1, c1;
  n = 0;
  if (brick[i] == BOMB) bombs[n++] = i;
  tens = take_brick(i);
  if (chain > 1) /* only what is multiplied earns a label, in its hole */
    bb_pop(SPR_POINTS, i % COLS * 32 + 16, (WALL_CY + i / COLS) * 8 + 16,
           tens * 10, chain, BB_YELLOW);
  if (!n) {
    bb_sfx(SFX_BRICK);
  }
  while (n) {
    i = bombs[--n];
    bb_sfx(SFX_BOMB);
    r1 = i / COLS;
    c1 = i % COLS;
    for (r = r1 ? r1 - 1 : 0; r <= r1 + 1 && r < ROWS; ++r) {
      for (c = c1 ? c1 - 1 : 0; c <= c1 + 1 && c < COLS; ++c) {
        j = r * COLS + c;
        if (brick[j] == GONE) continue;
        if (brick[j] == BOMB) bombs[n++] = j;
        take_brick(j);
      }
    }
  }
  bb_score(3, 0, score, 1, BB_WHITE);
}

/* The brick at a pixel, or NONE. */
static unsigned char brick_at(int x, int y) {
  unsigned char c, r = (y >> 3) - WALL_CY;
  if (r >= ROWS || (unsigned int)x >= 320) return NONE;
  c = r * COLS + (unsigned char)(x >> 5);
  return brick[c] == GONE ? NONE : c;
}

/* ── the bell ─────────────────────────────────────────────────────────── */

static void make_bells(void) {
  unsigned char k, y;
  const unsigned char *from = bb_tile_picture(TILE_BELL);
  unsigned int both;
  for (y = 0; y < 8; ++y) {
    both = (unsigned int)from[y] << 8 | from[y + 8];
    for (k = 0; k < 8; ++k) {
      bells[k][y] = both >> 8 >> k;
      bells[k][y + 8] = both >> k;
      bells[k][y + 16] = both << 8 >> k;
    }
  }
}

/* It glides from side to side in eight seconds, along the row over the wall; rung, it shakes and flashes. */
static void draw_bell(void) {
  unsigned char i, x;
  signed char s;
  if (bell_t) --bell_t;
  bell_way += 167;
  s = bb_sin(bell_way >> 8);
  bell_x = 155 + s + (s >> 4);
  for (i = 0; i < 3; ++i) bb_set_tile(bell_cx + i, 2, FLOOR(bell_cx + i, 2));
  x = bell_x + (bell_t & 2);
  bell_cx = (bell_x + (bell_t & 2)) >> 3;
  memcpy((unsigned char *)bb_tile_picture(BELL_LIVE), bells[x & 7], 24);
  for (i = 0; i < 3; ++i)
    bb_set_tile_col(bell_cx + i, 2, BELL_LIVE + i,
                    bell_t & 4 ? BB_WHITE : BB_YELLOW);
}

/* A ball whose middle is at x, up in the lane, rings it. */
static void ring_bell(int x) {
  unsigned int tens;
  x -= bell_x + 5;
  if (bell_t > BELL_STILL || x > 11 || x < -11) return;
  bell_t = 50;
  if (rings < 5) ++rings;
  tens = 25 * level * rings;
  add_score(tens);
  bb_pop(SPR_POINTS, bell_x + 5, 38, tens * 10, rings, BB_YELLOW);
  bb_score(3, 0, score, 1, BB_WHITE);
  bb_sfx(SFX_BELL);
}

/* ── the ball ─────────────────────────────────────────────────────────── */

#define RISING(i) ((unsigned char)((way[i] >> 8) + 0x40) < 0x80)

/* How far ball i leans from straight up or down, right being more than 0. */
static int lean(unsigned char i) {
  return RISING(i) ? (int)way[i] : (int)(0x8000u - way[i]);
}

static void set_lean(unsigned char i, int l) {
  way[i] = RISING(i) ? (unsigned int)l : 0x8000u - (unsigned int)l;
}

/* Ball i's steps from its way and speed: a unit is 2/3 of a pixel across and 23/64 down. */
static void set_steps(unsigned char i) {
  unsigned char a = way[i] >> 8;
  int s = speed[i] >> 2, v = s * bb_sin(a);
  stepx[i] = (v >> 6) + (v >> 7) + (v >> 8) - (v >> 11);
  v = s * bb_cos(a);
  stepy[i] = (v >> 10) - (v >> 6);
}

static void turn(unsigned char i, unsigned int to) {
  way[i] = to;
  set_steps(i);
}

/* What the ball leaves the bat and the bricks at. */
static unsigned int active_pace(void) {
  return slow_time ? pace / 5 * 3 : pace;
}

/* The ball hits brick n: through it, or back with `to` as its new way. Returns whether it goes through. */
static unsigned char hit_brick(unsigned char i, unsigned char n,
                               unsigned int to) {
  unsigned char steel = brick[n] == STEEL,
                through = !steel && (charged[i] || fire_time);
  if (!through) {
    speed[i] = active_pace();
    turn(i, to);
  }
  if (steel && !charged[i]) {
    brick[n] = CRACKED;
    draw_brick(n);
    bb_sfx(SFX_STEEL);
  } else {
    break_brick(n);
  }
  charged[i] = 0;
  return through;
}

/* Every fourth frame: the curve turns the ball, and the pull steepens and quickens it. */
static void bend(unsigned char i) {
  int l, s, c, t;
  unsigned int pull;
  if (spin[i]) {
    t = spin[i];
    curved[i] += bb_abs(t);
    if (curved[i] > 7822)
      spin[i] = 0; /* 43 degrees in all */
    else
      way[i] += t;
    spin[i] -= spin[i] / 14;
    if (spin[i] < 14 && spin[i] > -14) spin[i] = 0;
  }
  l = lean(i);
  s = bb_abs(bb_sin((unsigned char)(l >> 8)));
  c = bb_cos((unsigned char)(l >> 8));
  pull = 22;                             /* quarters of a unit a second */
  if (c < 51) pull += (51 - c) * 13 / 8; /* harder on a flat ball */
  t = (int)(pull * s / (speed[i] >> 2)) *
      5; /* the ways it turns toward the upright */
  if (l > t)
    set_lean(i, l - t);
  else if (l < -t)
    set_lean(i, l + t);
  speed[i] += (pull * c) >> 9;
  if (curved[i]) speed[i] += speed[i] / 70;
  if (speed[i] > FLIGHT_MAX) speed[i] = FLIGHT_MAX;
  set_steps(i);
}

/* When nothing has broken for a while: bend a rising ball toward the nearest brick (every eighth frame). */
static void seek(unsigned char i) {
  unsigned char n, r, c, x = (unsigned char)(ballx[i] >> 7), y = bally[i] >> 6;
  unsigned char dx, dy, best = 255;
  int tx = 0, ty = 0, cross;
  for (n = 0; n < BRICKS; ++n) {
    if (brick[n] == GONE) continue;
    r = n / COLS;
    c = 6 +
        n % COLS * 16; /* where the ball meets its middle, in pairs of pixels */
    dx = c > x ? c - x : x - c;
    r = (WALL_CY + r) * 8;
    dy = y > r ? y - r : r - y;
    if ((unsigned int)dx + dy >= best) continue;
    best = dx + dy;
    tx = (int)c - x;
    ty = (int)r - y;
  }
  /* which side of its way the brick is: tx is 3/4, ty 11/16 of a unit's quarter */
  cross =
    bb_sin(way[i] >> 8) * (ty * 11 / 16) + bb_cos(way[i] >> 8) * (tx * 3 / 4);
  if (cross > 900)
    way[i] += 2503;
  else if (cross < -900)
    way[i] -= 2503;
}

/* Where the ball lands on the bat aims it; a moving bat drags it along and makes it curve. */
static void off_the_bat(unsigned char i) {
  /* 16ths of a pixel from the bat's middle, where the bat was in mid-frame */
  int a = (ballx[i] >> 2) + BALL * 8 - batpos - batw * 8 + bat_v / 9, v, c;
  v = bat_v - ((int)(speed[i] >> 2) * bb_sin(way[i] >> 8) >> 5);
  spin[i] = v > 30 || v < -30 ? v * 3 / 2 : 0;
  curved[i] = 0;
  charged[i] = dash_t > 0;
  if (dash_t) smash_t = 40;
  chain = rings = 0;
  speed[i] = active_pace();
  /* 64ths; the bat's end is 66 degrees */
  a = bb_clamp(a * (1500 / batw) / 4, -3000, 3000);
  c = bb_cos((unsigned char)(a >> 6));
  a = (a << 2) + (int)((bat_v >> 2) * c / (int)(speed[i] >> 4)) * 4;
  turn(i, bb_clamp(a, -12800, 12800)); /* never grazing along */
  bally[i] = (BAT_TOP - BALL) << 6;
  bb_sfx(SFX_BAT);
}

static void move_ball(unsigned char i) {
  int x, y, to;
  unsigned char n;
  if ((((unsigned char)bb_frames + i) & 3) == 0) {
    if (since_break > SEEK_FRAMES && (bb_frames & 4) && RISING(i)) seek(i);
    bend(i);
  }
  /* across: what goes past a wall comes back */
  to = ballx[i] + stepx[i];
  if (to < LEFT_WALL << 6) {
    to = (LEFT_WALL << 7) - to;
    turn(i, 0u - way[i]);
    bb_sfx(SFX_BAT);
  } else if (to > (RIGHT_WALL - BALL) << 6) {
    to = ((RIGHT_WALL - BALL) << 6) - (to - ((RIGHT_WALL - BALL) << 6));
    turn(i, 0u - way[i]);
    bb_sfx(SFX_BAT);
  }
  n = stepx[i] ? brick_at((to >> 6) + (stepx[i] > 0 ? BALL - 1 : 0),
                          (bally[i] >> 6) + BALL / 2)
               : NONE;
  if (n == NONE || hit_brick(i, n, 0u - way[i])) ballx[i] = to;
  x = ballx[i] >> 6;
  /* up and down, the same; one brick a frame */
  to = bally[i] + stepy[i];
  if (to < TOP_WALL << 6) {
    to = (TOP_WALL << 7) - to;
    turn(i, 0x8000u - way[i]);
    bb_sfx(SFX_BAT);
  }
  n = n == NONE
        ? brick_at(x + BALL / 2, (to >> 6) + (stepy[i] > 0 ? BALL - 1 : 0))
        : NONE;
  if (n == NONE || hit_brick(i, n, 0x8000u - way[i])) bally[i] = to;
  y = bally[i] >> 6;
  if (y < TOP_WALL + 6) ring_bell(x + BALL / 2);
  if (stepy[i] > 0 && y + BALL >= BAT_TOP && y < BAT_TOP + 4 &&
      x + BALL > batx && x < batx + batw)
    off_the_bat(i);
  if (y >= BOTTOM) ballon[i] = 0;
}

/* Three balls: the first one in play, and copies fanned 26 degrees to its sides. */
static void split_ball(void) {
  unsigned char i, j;
  int l, fan = 4694;
  for (j = 0; j < BALLS && !ballon[j]; ++j);
  if (j == BALLS) return;
  for (i = 0; i < BALLS; ++i) {
    if (ballon[i]) continue;
    ballon[i] = 1;
    ballx[i] = ballx[j];
    bally[i] = bally[j];
    speed[i] = speed[j];
    charged[i] = charged[j];
    spin[i] = 0;
    curved[i] = 0;
    way[i] = way[j] + fan;
    fan = -fan;
    l = lean(i);
    if (l > 13200 || l < -13200)
      way[i] = (unsigned int)(l > 0 ? 13200 : -13200); /* never flat */
    set_steps(i);
  }
}

/* ── the bat and the prizes ───────────────────────────────────────────── */

/* A tap of the stick to one side, so many frames `since` the last: the second of two quick ones is a dash. Returns the
 * new count. */
static unsigned char quick_tap(unsigned char since, unsigned char left) {
  if (since >= TAP_FRAMES) return 0;
  dash_t = DASH_FRAMES;
  dash_left = left;
  return 255;
}

static void move_bat(void) {
  int was = batpos, step;
  if (tap_l < 255) ++tap_l;
  if (tap_r < 255) ++tap_r;
  if (dash_t) --dash_t;
  if (bb_btnp(BB_LEFT)) tap_l = quick_tap(tap_l, 1);
  if (bb_btnp(BB_RIGHT)) tap_r = quick_tap(tap_r, 0);
  step = dash_t * 3; /* nearly twice as fast, easing off */
  if (bb_btn(BB_LEFT)) batpos -= bat_speed + (dash_left ? step : 0);
  if (bb_btn(BB_RIGHT)) batpos += bat_speed + (dash_left ? 0 : step);
  batpos = bb_clamp(batpos, LEFT_WALL << 4, (RIGHT_WALL - batw) << 4);
  batx = batpos >> 4;
  bat_v = (batpos - was) * 14 / 3;
}

static void catch_prize(unsigned char kind) {
  bb_sfx(kind == SPR_PICKUP_N ? SFX_STEEL : SFX_PICKUP);
  if (kind == SPR_PICKUP_W || kind == SPR_PICKUP_N) {
    batw = kind == SPR_PICKUP_W ? BAT_WIDE : BAT_THIN;
    wide_time = PRIZE_FRAMES;
  } else if (kind == SPR_PICKUP_S)
    slow_time = PRIZE_FRAMES;
  else if (kind == SPR_PICKUP_F)
    fire_time = FIRE_FRAMES;
  else if (kind == SPR_PICKUP_M)
    split_ball();
  else if (lives < 9)
    ++lives;
  hud();
}

static void move_prizes(void) {
  unsigned char i;
  int y;
  for (i = 0; i < PRIZES; ++i) {
    if (!prizeon[i]) continue;
    prizey[i] += prize_speed;
    y = prizey[i] >> 4;
    if (y > BAT_TOP - 10 && y < BAT_TOP + 5 && prizex[i] + 22 > batx &&
        prizex[i] < batx + batw) {
      catch_prize(prizeon[i]);
      prizeon[i] = 0;
    } else if (y >= BOTTOM)
      prizeon[i] = 0;
  }
}

/* The prizes take turns at two sprites: with more than two falling they flicker. */
static void draw_prizes(void) {
  unsigned char s, k, i = next_prize;
  for (s = SLOT_PRIZE; s < SLOT_PRIZE + 2; ++s) {
    for (k = 0; k < PRIZES; ++k) {
      i = (i + 1) & (PRIZES - 1);
      if (prizeon[i]) break;
    }
    if (s > SLOT_PRIZE && bb_pop_show(s, SPR_POINTS)) return;
    if (k == PRIZES || (s > SLOT_PRIZE && i == next_prize))
      bb_spr_hide(s);
    else
      bb_spr(s, prizeon[i], prizex[i], prizey[i] >> 4);
    if (s == SLOT_PRIZE) next_prize = i;
  }
}

/* Over the bat: the prize at work and its seconds left, else what has just happened. */
static void draw_label(void) {
  static const char *shown;
  const char *text = 0;
  unsigned int t = 0;
  unsigned char i, cx = 17, colour = BB_CYAN;
  if (fire_time) {
    text = "FIRE";
    colour = BB_YELLOW;
    t = fire_time;
  } else if (slow_time) {
    text = "SLOW";
    t = slow_time;
  } else if (wide_time) {
    text = batw == BAT_WIDE ? "WIDE" : "NARROW";
    colour = batw == BAT_WIDE ? BB_GREEN : BB_RED;
    if (batw != BAT_WIDE) cx = 16;
    t = wide_time;
  } else if (saved && state == LAUNCH) {
    text = "BALL SAVED";
    cx = 15;
  } else if (smash_t)
    text = "SMASH!";
  if (smash_t) --smash_t;
  t = (t + 49) / 50;
  if (text == shown && t == label) return;
  shown = text;
  label = t;
  for (i = 15; i < 25; ++i) bb_set_tile(i, LABEL_CY, FLOOR(i, LABEL_CY));
  if (!text) return;
  bb_text(cx, LABEL_CY, text, colour);
  if (t) bb_num(23, LABEL_CY, t, 1, BB_WHITE);
}

static void draw(void) {
  unsigned char i;
  crumbs();
  draw_label();
  bb_spr(SLOT_BAT, SPR_BAT_L, batx, BAT_Y);
  bb_spr(SLOT_BAT + 1, SPR_BAT_R, batx + batw - 24, BAT_Y);
  if (batw == BAT_THIN)
    bb_spr_hide(SLOT_BAT + 2);
  else {
    bb_spr_size(SLOT_BAT + 2, batw == BAT_WIDE, 0);
    bb_spr(SLOT_BAT + 2, SPR_BAT_M, batx + 20, BAT_Y);
  }
  for (i = 0; i < BALLS; ++i) {
    if (!ballon[i]) {
      bb_spr_hide(SLOT_BALL + i);
      continue;
    }
    bb_spr(SLOT_BALL + i, (bb_frames & 8) ? SPR_BALL : SPR_BALL_TURNED,
           (ballx[i] >> 6) - 1, (bally[i] >> 6) - 1);
    if (fire_time)
      bb_spr_color(SLOT_BALL + i, (bb_frames & 2) ? BB_ORANGE : BB_RED);
    else if (charged[i])
      bb_spr_color(SLOT_BALL + i, BB_CYAN);
  }
  draw_prizes();
}

/* ── the game ─────────────────────────────────────────────────────────── */

static void clear_prizes(void) {
  unsigned char i;
  for (i = 0; i < PRIZES; ++i) prizeon[i] = 0;
  wide_time = slow_time = fire_time = 0;
  batw = BAT_W;
}

/* One ball, waiting on the bat. */
static void new_ball(void) {
  ballon[0] = 1;
  ballon[1] = ballon[2] = 0;
  charged[0] = 0;
  spin[0] = 0;
  curved[0] = 0;
  since_break = in_play = 0;
  saved = 0;
  state = LAUNCH;
  hud();
}

static void middle_bat(void) {
  batpos = (LEFT_WALL + (RIGHT_WALL - LEFT_WALL - BAT_W) / 2) * 16 + 8;
  batx = batpos >> 4;
}

static void serve(void) {
  pace = PACE_0;
  clear_prizes();
  middle_bat();
  new_ball();
}

static void start_game(void) {
  score = 0;
  lives = 3;
  level = 1;
  state = LAUNCH;
  saves = 0;
  tap_l = tap_r = 255;
  build_wall();
  serve();
}

/* The ball waits on the bat for fire or up, and goes up 35 to 43 degrees to either side. */
static void launch(void) {
  unsigned int a = 6450u + bb_rnd() * 5;
  chain = rings = 0;
  move_bat();
  ballx[0] = (batx + batw / 2 - BALL / 2) << 6;
  bally[0] = (BAT_TOP - BALL - 1) << 6;
  if (!bb_btnp(BB_FIRE | BB_UP)) return;
  speed[0] = pace;
  turn(0, bb_rnd() & 1 ? a : 0u - a);
  state = PLAY;
}

static void ball_lost(void) {
  clear_prizes();
  if (level == 1 && !saved && saves < SAVES &&
      in_play < SAVER_FRAMES) { /* given back */
    ++saves;
    new_ball();
    saved = 1;
    bb_sfx(SFX_PICKUP);
    return;
  }
  --lives;
  hud();
  bb_sfx(SFX_LOST);
  if (lives) {
    state = DEAD;
    pause = DEAD_FRAMES;
    return;
  }
  state = OFFER;
  pause = OFFER_FRAMES;
  bb_text(14, 14, "GAME  OVER", BB_RED);
  best = bb_best(15, 15, score, best);
  bb_text(14, 16, "CONTINUE?", BB_WHITE);
}

static void play(void) {
  unsigned char i, any = 0;
  move_bat();
  if (wide_time && --wide_time == 0) batw = BAT_W;
  if (slow_time) --slow_time;
  if (fire_time) --fire_time;
  move_prizes();
  if (since_break < 60000u) ++since_break;
  if (in_play < 60000u) ++in_play;
  for (i = 0; i < BALLS; ++i) {
    if (!ballon[i]) continue;
    move_ball(i);
    any |= ballon[i];
  }
  if (!any)
    ball_lost();
  else if (!bricks) {
    bb_sfx(SFX_CLEAR);
    state = CLEAR;
    pause = CLEAR_FRAMES;
  }
}

static void title(void) {
  unsigned char i, a;
  state = TITLE;
  level = 1;
  lives = 3;
  bb_spr_all_hide();
  bb_pop_on = 0;
  build_wall();
  for (i = 3 * COLS; i < BRICKS; ++i) {
    brick[i] = GONE;
    draw_brick(i);
  }
  clear_prizes();
  bb_show_best(14, 0, best);
  do {
    bb_frame();
    /* the ball bobs over the bat, back and forth */
    a = (unsigned char)bb_frames;
    batx = 133 + (bb_sin(a) * 88 >> 7);
    ballon[0] = 1;
    ballx[0] = (batx + BAT_W / 2 - BALL / 2) << 6;
    bally[0] = (BAT_TOP - 20 + (bb_sin(a << 1) >> 4)) << 6;
    draw();
    bb_ai_choice(12);
    bb_press_fire(14, BB_YELLOW);
  } while (!bb_btnp(BB_FIRE));
}

/* Game over: fire within nine seconds plays on against the same wall, the score from nothing. */
static void offer(void) {
  unsigned char i, r;
  bb_num(24, 16, pause / 50, 1, BB_YELLOW);
  if (bb_btnp(BB_FIRE) && pause < OFFER_FRAMES - GRACE_FRAMES) {
    for (i = 14; i < 27; ++i)
      for (r = 14; r < 17; ++r) bb_set_tile(i, r, FLOOR(i, r));
    score = 0;
    lives = 3;
    serve();
  } else if (!pause) {
    title();
    start_game();
  }
}

int main(void) {
  bb_init();
  make_bells();
  wall_colours();
  bb_music(SONG_BOUNCE);
  title();
  start_game();
  for (;;) {
    bb_frame();
    draw_bell(); /* ahead of the beam */
    if (pause) --pause;
    if (state == PLAY)
      play();
    else if (state == LAUNCH)
      launch();
    else if (state == OFFER)
      offer();
    else if (!pause && state == DEAD) {
      pace = pace > PACE_0 + PACE_RELIEF ? pace - PACE_RELIEF : PACE_0;
      middle_bat();
      new_ball();
    } else if (!pause) {
      if (level < 99) ++level;
      build_wall();
      serve();
    }
    draw();
  }
}
