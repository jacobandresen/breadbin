/* Bouncer - bricks, a bat and a ball, for the C64.
 * Made with the breadbin Studio.
 *
 *   joystick left/right  move the bat (two quick taps: dash)      fire or up  serve the ball
 *
 * The rules are blip's (blip-spec's bouncer.spec). Break every brick to clear the level: steel takes two hits, a bomb
 * takes its neighbours along. Bricks broken before the ball is back on the bat pay up to five times. Prizes fall:
 *   W a wide bat   N a narrow one   S a slower ball   M three balls   F fire: through the bricks   L a life
 *
 * The ball's way is an angle and a speed on a field of 480 x 512 units; the field is 272 x 184 pixels. */

#include "bb.h"
#include "assets.h"

#define SLOT_BAT   0 /* 0..2 */
#define SLOT_BALL  3 /* 3..5 */
#define SLOT_PRIZE 6 /* 6 and 7, shared by all the prizes in turn */
#define BALLS      3
#define PRIZES     8

#define LEFT_WALL  24 /* the field in pixels: x 24..295, y 16..199 */
#define RIGHT_WALL 296
#define TOP_WALL   16
#define BOTTOM     200
#define BAT_Y      181 /* the bat's sprite; its top is 2 rows lower */
#define BAT_TOP    183
#define BALL       8 /* the ball is 8x8, in the sprite's corner */

#define COLS       10
#define ROWS       6
#define BRICKS     (COLS * ROWS)
#define WALL_CX    5 /* the wall's first cell; a brick is three cells */
#define WALL_CY    3
#define NONE       0xff

#define BAT_W      45 /* widths in pixels */
#define BAT_WIDE   74
#define BAT_THIN   26

/* times in frames, 50 a second; speeds in units a second,*/
#define PACE_0       240
#define PACE_MAX     420
#define PACE_BRICK   7
#define PACE_RELIEF  60
#define FLIGHT_MAX   546
#define TAP_FRAMES   14
#define DASH_FRAMES  18
#define PRIZE_FRAMES 400
#define FIRE_FRAMES  250
#define SEEK_FRAMES  250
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
unsigned char bat_speed = 51; /* 16ths of a pixel a frame */
unsigned char prize_speed = 14;

static unsigned char brick[BRICKS];
static unsigned char bricks, chain;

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
static unsigned char saved, saves;
static unsigned char state, lives, level, flash_t, flash_col;
static unsigned int score; /* in tens */

static void hud(void) {
  unsigned char i;
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_num(3, 0, score, 5, BB_WHITE);
  bb_text(8, 0, "0", BB_WHITE);
  bb_text(16, 0, "LV", BB_GREY);
  bb_num(19, 0, level, 2, BB_LIGHTGREY);
  bb_text(25, 0,
          batw == BAT_WIDE   ? "W"
          : batw == BAT_THIN ? "N"
                             : " ",
          BB_CYAN);
  bb_text(27, 0, slow_time ? "S" : " ", BB_LIGHTGREEN);
  bb_text(29, 0, fire_time ? "F" : " ", BB_ORANGE);
  for (i = 0; i < 4; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, i < lives ? TILE_HEART : 32,
                    i < lives ? BB_RED : BB_BLACK);
  }
}

static void flash(unsigned char color, unsigned char t) {
  flash_col = color;
  flash_t = t;
}

/* ── the wall ─────────────────────────────────────────────────────────── */

static void draw_brick(unsigned char i) {
  unsigned char r = i / COLS, cx = WALL_CX + i % COLS * 3, cy = WALL_CY + r,
                k = brick[i], t;
  if (k == GONE) {
    bb_set_tile(cx, cy, 32);
    bb_set_tile(cx + 1, cy, 32);
    bb_set_tile(cx + 2, cy, 32);
    return;
  }
  t = k == PLAIN     ? TILE_RED_BRICK + r * 3
      : k == STEEL   ? TILE_STEEL
      : k == CRACKED ? TILE_CRACKED
                     : TILE_BOMB;
  bb_set_tile(cx, cy, t);
  bb_set_tile(cx + 1, cy, t + 1);
  bb_set_tile(cx + 2, cy, t + 2);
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
  n = (unsigned char)(r * 9 / 5);
  off = (unsigned char)(r * 9 % 5 ? 1 : 0);
  return c == n || c == n + off || 9 - c == n || 9 - c == n + off;
}

static void build_wall(void) {
  unsigned char i = 0, r, c, n = (level - 1) & 7, bombs = 0, odds = 0;
  if (level >= 4)
    odds = level >= 9
             ? 77
             : (level - 3) * 13; /* steel: 5 in 100 more each level, to 30 */
  bb_room(ROOM_COURT);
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

static void drop_prize(unsigned char i) {
  unsigned char k;
  if (bb_rnd() >= 77) return; /* three in ten */
  for (k = 0; k < PRIZES && prizeon[k]; ++k);
  if (k == PRIZES) return;
  prizeon[k] = prize_kinds[bb_rnd() % 12];
  prizex[k] = WALL_CX * 8 + i % COLS * 24;
  prizey[k] = (WALL_CY + i / COLS) * 8 * 16;
}

/* Brick i goes: its points, the ball quicker, perhaps a prize. */
static void take_brick(unsigned char i) {
  unsigned int tens;
  brick[i] = GONE;
  draw_brick(i);
  --bricks;
  since_break = 0;
  if (chain < 5) ++chain;
  tens = (unsigned int)(ROWS - i / COLS) * level * chain;
  score = score > 65535u - tens ? 65535u : score + tens;
  pace += PACE_BRICK;
  if (pace > PACE_MAX) pace = PACE_MAX;
  drop_prize(i);
}

/* A brick breaks; a bomb takes the eight round it along, and sets off the bombs among them. */
static void break_brick(unsigned char i) {
  static unsigned char bombs[4], n;
  unsigned char r, c, j, r1, c1;
  n = 0;
  if (brick[i] == BOMB) bombs[n++] = i;
  take_brick(i);
  if (!n) {
    flash(BB_LIGHTBLUE, 3);
    bb_sfx(SFX_BRICK);
  }
  while (n) {
    i = bombs[--n];
    flash(BB_ORANGE, 6);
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
  bb_num(3, 0, score, 5, BB_WHITE);
}

/* The brick at a pixel, or NONE. */
static unsigned char brick_at(int x, int y) {
  unsigned char c, r = (unsigned char)((y >> 3) - WALL_CY);
  c = (unsigned char)((x >> 3) - WALL_CX);
  if (r >= ROWS || c >= COLS * 3) return NONE;
  c = r * COLS + c / 3;
  return brick[c] == GONE ? NONE : c;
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

/* Ball i's steps from its way and speed: a unit is 17/30 of a pixel across and 23/64 down. */
static void set_steps(unsigned char i) {
  unsigned char a = way[i] >> 8;
  int s = speed[i] >> 2, v = s * bb_sin(a);
  stepx[i] = (v >> 6) + (v >> 7) - (v >> 11);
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
    curved[i] += t < 0 ? -t : t;
    if (curved[i] > 7822)
      spin[i] = 0; /* 43 degrees in all */
    else
      way[i] += t;
    spin[i] -= spin[i] / 14;
    if (spin[i] < 14 && spin[i] > -14) spin[i] = 0;
  }
  l = lean(i);
  s = bb_sin((unsigned char)(l >> 8));
  c = bb_cos((unsigned char)(l >> 8));
  if (s < 0) s = -s;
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
  unsigned char n, r, c, x = (unsigned char)((ballx[i] >> 6) - LEFT_WALL) >> 1,
                         y = (unsigned char)(bally[i] >> 6);
  unsigned char dx, dy, best = 255;
  int tx = 0, ty = 0, cross;
  for (n = 0; n < BRICKS; ++n) {
    if (brick[n] == GONE) continue;
    r = n / COLS;
    c = 12 + n % COLS *
               12; /* the brick's middle, in pairs of pixels from the wall */
    dx = c > x ? c - x : x - c;
    r = (WALL_CY + r) * 8;
    dy = y > r ? y - r : r - y;
    if ((unsigned int)dx + dy >= best) continue;
    best = dx + dy;
    tx = (int)c - x;
    ty = (int)r - y;
  }
  /* which side of its way the brick is: tx is 7/8, ty 11/16 of a unit's quarter */
  cross =
    bb_sin(way[i] >> 8) * (ty * 11 / 16) + bb_cos(way[i] >> 8) * (tx * 7 / 8);
  if (cross > 900)
    way[i] += 2503;
  else if (cross < -900)
    way[i] -= 2503;
}

/* Where the ball lands on the bat aims it; a moving bat drags it along and makes it curve. */
static void off_the_bat(unsigned char i) {
  /* 16ths of a pixel from the bat's middle, where the bat was in mid-frame */
  int a = (ballx[i] >> 2) + BALL * 8 - batpos - batw * 8 + bat_v / 11, v, c;
  v = bat_v - ((int)(speed[i] >> 2) * bb_sin(way[i] >> 8) >> 5);
  spin[i] = v > 30 || v < -30 ? v * 3 / 2 : 0;
  curved[i] = 0;
  charged[i] = dash_t > 0;
  chain = 0;
  speed[i] = active_pace();
  a = a * (1500 / batw) / 4; /* 64ths; the bat's end is 66 degrees */
  if (a > 3000) a = 3000;
  if (a < -3000) a = -3000;
  c = bb_cos((unsigned char)(a >> 6));
  a = (a << 2) + (int)((bat_v >> 2) * c / (int)(speed[i] >> 4)) * 4;
  if (a > 12800) a = 12800; /* never grazing along */
  if (a < -12800) a = -12800;
  turn(i, (unsigned int)a);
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

static void move_bat(void) {
  int was = batpos, step;
  if (tap_l < 255) ++tap_l;
  if (tap_r < 255) ++tap_r;
  if (dash_t) --dash_t;
  if (bb_btnp(BB_LEFT)) {
    if (tap_l < TAP_FRAMES) {
      dash_t = DASH_FRAMES;
      dash_left = 1;
      tap_l = 255;
    } else
      tap_l = 0;
  }
  if (bb_btnp(BB_RIGHT)) {
    if (tap_r < TAP_FRAMES) {
      dash_t = DASH_FRAMES;
      dash_left = 0;
      tap_r = 255;
    } else
      tap_r = 0;
  }
  step = dash_t * 5 / 2; /* nearly twice as fast, easing off */
  if (bb_btn(BB_LEFT)) batpos -= bat_speed + (dash_left ? step : 0);
  if (bb_btn(BB_RIGHT)) batpos += bat_speed + (dash_left ? 0 : step);
  if (batpos < LEFT_WALL << 4) batpos = LEFT_WALL << 4;
  if (batpos > (RIGHT_WALL - batw) << 4) batpos = (RIGHT_WALL - batw) << 4;
  batx = batpos >> 4;
  bat_v = (batpos - was) * 11 / 2;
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
    if (k == PRIZES || (s > SLOT_PRIZE && i == next_prize))
      bb_spr_hide(s);
    else
      bb_spr(s, prizeon[i], prizex[i], prizey[i] >> 4);
    if (s == SLOT_PRIZE) next_prize = i;
  }
}

static void draw(void) {
  unsigned char i;
  bb_spr(SLOT_BAT, SPR_BAT_L, batx, BAT_Y);
  bb_spr(SLOT_BAT + 1, SPR_BAT_R, batx + batw - 24, BAT_Y);
  if (batw == BAT_WIDE)
    bb_spr(SLOT_BAT + 2, SPR_BAT_M, batx + 25, BAT_Y);
  else
    bb_spr_hide(SLOT_BAT + 2);
  for (i = 0; i < BALLS; ++i) {
    if (!ballon[i]) {
      bb_spr_hide(SLOT_BALL + i);
      continue;
    }
    bb_spr(SLOT_BALL + i, SPR_BALL, ballx[i] >> 6, bally[i] >> 6);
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
  saves = 0;
  tap_l = tap_r = 255;
  build_wall();
  serve();
}

/* The ball waits on the bat for fire or up, and goes up 35 to 43 degrees to either side. */
static void launch(void) {
  unsigned int a = 6450u + bb_rnd() * 5;
  chain = 0;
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
    flash(BB_CYAN, 10);
    return;
  }
  --lives;
  hud();
  flash(BB_RED, 10);
  bb_sfx(SFX_LOST);
  if (lives) {
    state = DEAD;
    pause = DEAD_FRAMES;
    return;
  }
  state = OFFER;
  pause = OFFER_FRAMES;
  bb_text(14, 14, "GAME  OVER", BB_RED);
  bb_text(14, 16, "CONTINUE?", BB_WHITE);
}

static void play(void) {
  unsigned char i, any = 0;
  move_bat();
  if (wide_time && --wide_time == 0) {
    batw = BAT_W;
    hud();
  }
  if (slow_time && --slow_time == 0) hud();
  if (fire_time && --fire_time == 0) hud();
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
  state = TITLE;
  level = 1;
  lives = 3;
  bb_spr_all_hide();
  build_wall();
  bb_text(13, 14, "PRESS FIRE", BB_WHITE);
  do bb_frame();
  while (!bb_btnp(BB_FIRE));
}

/* Game over: fire within nine seconds plays on against the same wall, the score from nothing. */
static void offer(void) {
  unsigned char i;
  bb_num(24, 16, pause / 50, 1, BB_YELLOW);
  if (bb_btnp(BB_FIRE) && pause < OFFER_FRAMES - GRACE_FRAMES) {
    for (i = 14; i < 25; ++i) {
      bb_set_tile(i, 14, 32);
      bb_set_tile(i, 16, 32);
    }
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
  /* C64 Trick: VIC-II raster split for a crisp blue HUD strip above the black playfield. */
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_music(SONG_MARCH);
  title();
  start_game();
  for (;;) {
    bb_frame();
    if (flash_t) {
      --flash_t;
      bb_split(1, 1, BB_BLACK, flash_t ? flash_col : BB_BLACK);
    }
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
