/* Serpent - a snake that grows through a meadow.
 * Made with the Breadbin Studio.
 *
 *   joystick 4-way  steer       fire  start
 *
 * The rules are blip's (blip-spec's serpent.spec), played on a wider meadow. Eat apples to grow; every 5 raise the
 * level, which is faster and has its own rocks. A golden mouse runs from you and pays five apples; shears trim a long
 * tail. */

#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbbest.h"

#include <string.h>

#define MAX_LEN 256 /* ring buffer size (power of 2 for & 255) */
enum {
  SLOT_HEAD,
  SLOT_APPLE,
  SLOT_MOUSE,
  SLOT_SHEARS,
  SLOT_POINTS,
  SLOT_PLATE
};

enum { D_UP, D_RIGHT, D_DOWN, D_LEFT };

static const signed char dx[4] = {0, 1, 0, -1};
static const signed char dy[4] = {-1, 0, 1, 0};

/* tuning knobs (times in frames, 50 a second) */
unsigned char start_ms = 180; /* a step at level 1, in milliseconds */
unsigned char min_ms = 70;    /* the quickest step */
unsigned char level_ms = 10;  /* a step is this much quicker each level */
unsigned char streak_steps =
  22; /* a run of quick apples is lost after this many steps */
unsigned char hop_frames = 28; /* the golden mouse hops this often, */
unsigned char mouse_sees = 5;  /* from a head this many cells off */

#define START_LEN     4
#define APPLES_LEVEL  5
#define MOUSE_EVERY   3
#define MOUSE_FRAMES  300
#define SHEARS_FROM   25
#define SHEARS_CUT    4
#define SHEARS_FRAMES 350
#define SETTLE_FRAMES 60 /* new rocks show this long before they are solid */
#define CRASH_FRAMES  75
#define OVER_FRAMES   100

/* the meadow inside its hedge, and its middle */
#define LEFT  2
#define TOP   3
#define WIDE  36
#define TALL  20
#define MID_X 20
#define MID_Y 13

enum { PLAY, CRASHED, OVER };

static unsigned char sx[MAX_LEN], sy[MAX_LEN];
static unsigned char head_i, tail_i, slen;
static unsigned char dir, was, qlen, q[2]; /* was: the step before's way */
static unsigned char fx, fy;               /* apple cell */
static unsigned char mx, my, hop; /* golden mouse, and frames since it hopped */
static unsigned char shx, shy;    /* shears */
static unsigned int mttl, shttl; /* frames the mouse and the shears have left */
#define MAX_ROCKS 40
static unsigned char rx[MAX_ROCKS], ry[MAX_ROCKS], rocks,
  settle; /* settle: frames until new rocks are solid */
static unsigned char lives, level, eaten, run, since_eat, step_ms, step_t;
static unsigned char state, pause;
static unsigned int score, best; /* in tens */

/* What the latest apple in a run of quick ones was multiplied by. */
static unsigned char streak(void) {
  return run > 5 ? 5 : run ? run : 1;
}

/* Points for what the head is on, and they rise from there. */
static void add_score(unsigned int tens, unsigned char times) {
  unsigned char y = sy[head_i];
  tens *= times;
  score = score > 65535u - tens ? 65535u : score + tens;
  if (y < 6) y += 4; /* under the head, not on the hedge */
  bb_pop(SPR_POINTS, sx[head_i] * 8 + 4, y * 8 - 2, tens * 10, times, BB_BLACK);
}

/* The plate that says which level this is, up for a while as it begins. */
#define PLATE_FRAMES 75
static unsigned char plate_t;

/* The number goes into the last of its three pictures: each pixel is two bits, 01 the black and 10 the yellow. */
static void show_plate(void) {
  static unsigned char rows[63];
  const unsigned char *tens = bb_pop_font[level / 10],
                      *ones = bb_pop_font[level % 10];
  unsigned char i, bits, *row = rows;
  memset(rows, 0, sizeof rows);
  for (i = 0; i < 13; ++i, row += 3) {
    row[0] = row[1] = row[2] = i && i < 12 ? 0x55 : 0xff;
    row[2] |= 0x03;
    if (i < 3 || i > 9) continue;
    bits = level > 9 ? *tens++ : *ones++;
    if (bits & 8) row[0] ^= 0x03;
    if (bits & 4) row[1] ^= 0xc0;
    if (bits & 2) row[1] ^= 0x30;
    if (level < 10) continue;
    bits = *ones++;
    if (bits & 8) row[1] ^= 0x03;
    if (bits & 4) row[2] ^= 0xc0;
    if (bits & 2) row[2] ^= 0x30;
  }
  bb_spr_load(SPR_PLATE_3, rows, 0, BB_YELLOW);
  plate_t = PLATE_FRAMES;
}

static void hud(void) {
  unsigned char i;
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_score(3, 0, score, 1, BB_WHITE);
  bb_text(9, 0, streak() > 1 ? "X" : "  ", BB_YELLOW);
  if (streak() > 1) bb_num(10, 0, streak(), 1, BB_YELLOW);
  bb_text(16, 0, "LEVEL", BB_LIGHTGREY);
  bb_score(22, 0, level, 0, BB_WHITE);
  for (i = 0; i < 3; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, i < lives ? TILE_HEART : 32,
                    i < lives ? BB_RED : BB_BLACK);
  }
}

static unsigned char dist(unsigned char ax, unsigned char ay, unsigned char bx,
                          unsigned char by) {
  return (ax > bx ? ax - bx : bx - ax) + (ay > by ? ay - by : by - ay);
}

static unsigned char is_free(unsigned char cx, unsigned char cy) {
  if (bb_fget(bb_tile(cx, cy)) & (FLAG_SOLID | FLAG_FOOD)) return 0;
  if (mttl && cx == mx && cy == my) return 0;
  if (shttl && cx == shx && cy == shy) return 0;
  return 1;
}

static unsigned char find_x, find_y;

/* A free cell at least `away` from the head, at random; the nearest to that 200 tries find. */
static void find_free(unsigned char away) {
  unsigned char tries = 200, cx, cy, d, best_d = 0;
  while (tries--) {
    cx = LEFT + bb_rnd() % WIDE;
    cy = TOP + bb_rnd() % TALL;
    if (!is_free(cx, cy)) continue;
    d = dist(cx, cy, sx[head_i], sy[head_i]);
    if (d < best_d) continue;
    best_d = d;
    find_x = cx;
    find_y = cy;
    if (d >= away) return;
  }
}

/* An item or the head: a picture whose middle is over a cell's. */
static void over_cell(unsigned char slot, unsigned char img, unsigned char cx,
                      unsigned char cy) {
  bb_spr(slot, img, (int)cx * 8 - 8, (int)cy * 8 - 6);
}

static void spawn_apple(void) {
  find_free(0);
  fx = find_x;
  fy = find_y;
  bb_set_tile(fx, fy, TILE_APPLE);
  over_cell(SLOT_APPLE, SPR_APPLE, fx, fy);
}

static unsigned char lawn[25][40]; /* the bare meadow */

/* The patches of sun have a colour for each time of day. */
static unsigned char dusk, patch_ink;
static void patch(unsigned char cx, unsigned char cy) {
  unsigned char t = bb_tile(cx, cy);
  if (t == TILE_SUN || t == TILE_SUN_THIN) bb_tile_color_at(cx, cy, patch_ink);
}

/* The lawn again where something was, or the rock that stands there. */
static void clear_cell(unsigned char cx, unsigned char cy) {
  unsigned char i;
  for (i = 0; i < rocks; ++i) {
    if (rx[i] == cx && ry[i] == cy) {
      bb_set_tile(cx, cy, TILE_ROCK);
      return;
    }
  }
  bb_set_tile(cx, cy, lawn[cy][cx]);
  patch(cx, cy);
}

static void drop_tail(void) {
  unsigned char d = 0, next;
  clear_cell(sx[tail_i], sy[tail_i]);
  ++tail_i;
  if (--slen < 2) return;
  next = tail_i + 1; /* the new end thins out, away from it */
  while (d < 3 && ((unsigned char)(sx[tail_i] + dx[d]) != sx[next] ||
                   (unsigned char)(sy[tail_i] + dy[d]) != sy[next]))
    ++d;
  bb_set_tile(sx[tail_i], sy[tail_i], TILE_TAIL + d);
}

/* The body where it came in going `from` and left going `to`. */
static unsigned char bend(unsigned char from, unsigned char to) {
  if (from == to) return from & 1 ? TILE_BODY : TILE_BODY_V;
  from ^= 2; /* the side it came in by */
  return TILE_TURN + (((from + 1) & 3) == to ? from : to);
}

/* The level's rocks, as a list. They are painted in MAP: "rocks 1" is level 2's, and after the last room it goes round
 * again. */
static void lay_out(void) {
  unsigned char cx, cy;
  const unsigned char *at = BB_SPARE;
  rocks = 0;
  if (level < 2) return;
  bb_room_get(ROOM_ROCKS_1 + (level - 2) % (ROOM_COUNT - ROOM_ROCKS_1),
              BB_SPARE);
  for (cy = 0; cy < 25; ++cy) {
    for (cx = 0; cx < 40; ++cx) {
      if (*at++ != TILE_ROCK || rocks == MAX_ROCKS) continue;
      rx[rocks] = cx;
      ry[rocks++] = cy;
    }
  }
}

/* A new level's rocks under a moving snake: none on it, on an item or in its next three steps, and none solid yet. */
static void raise_rocks(void) {
  unsigned char i, k, n, kept = 0, cx, cy, x = sx[head_i], y = sy[head_i];
  n = rocks;
  rocks = 0;
  for (i = 0; i < n; ++i)
    if (bb_tile(rx[i], ry[i]) == TILE_ROCK) clear_cell(rx[i], ry[i]);
  lay_out();
  n = rocks;
  for (i = 0; i < n; ++i) {
    cx = rx[i];
    cy = ry[i];
    if (!is_free(cx, cy)) continue;
    for (k = 1; k < 4; ++k)
      if (cx == (unsigned char)(x + dx[dir] * k) &&
          cy == (unsigned char)(y + dy[dir] * k))
        break;
    if (k < 4) continue;
    rx[kept] = cx;
    ry[kept] = cy;
    ++kept;
    /* its picture as plain hires dots: the ghost of a rock */
    bb_set_tile_col(cx, cy, TILE_ROCK, BB_GREEN);
  }
  rocks = kept;
  settle = SETTLE_FRAMES;
}

static unsigned char rock_at(unsigned char cx, unsigned char cy) {
  unsigned char i;
  for (i = 0; i < rocks; ++i)
    if (rx[i] == cx && ry[i] == cy) return 1;
  return 0;
}

static void queue_dir(unsigned char nd) {
  unsigned char last = qlen ? q[qlen - 1] : dir;
  if (nd == last || (nd ^ 2) == last) return;
  if (qlen < 2) q[qlen++] = nd;
}

/* A turn for each push of the stick. (Not while it is held: rolled from right
 * to up it is both for a while, and the snake would turn up, right and up.) */
static void read_stick(void) {
  if (bb_btnp(BB_UP)) queue_dir(D_UP);
  if (bb_btnp(BB_DOWN)) queue_dir(D_DOWN);
  if (bb_btnp(BB_LEFT)) queue_dir(D_LEFT);
  if (bb_btnp(BB_RIGHT)) queue_dir(D_RIGHT);
}

static void set_speed(void) {
  unsigned int quicker = (unsigned int)(level - 1) * level_ms;
  step_ms = quicker > (unsigned int)(start_ms - min_ms)
              ? min_ms
              : (unsigned char)(start_ms - quicker);
}

/* The day passes as the levels go by: morning, a golden afternoon from level 4,
 * sunset from 7 and dusk from 10. The light falls on the lawn and the tops of
 * the hedge; all else keeps its colours. */
static unsigned char light(void) {
  static const unsigned char
    lights[4] = {BB_LIGHTGREEN, BB_YELLOW, BB_PINK, BB_LIGHTBLUE},
    patches[4] = {BB_YELLOW, BB_YELLOW, BB_PURPLE,
                  BB_BLUE}; /* below 8, or the cell would be in multicolour */
  unsigned char hour = level > 9 ? 3 : (unsigned char)(level - 1) / 3;
  dusk = hour == 3;
  patch_ink = patches[hour];
  return lights[hour];
}

/* The light of this level falls on the lawn. */
static void lighten(void) {
  unsigned char x, y;
  bb_split(1, 1, light(), BB_BLACK);
  for (y = TOP; y < TOP + TALL; ++y)
    for (x = LEFT; x < LEFT + WIDE; ++x) patch(x, y);
}

/* An owl in the hedge, which blinks, and two butterflies over the lawn, or
 * fireflies at dusk. They only pass the time, and make way for the plate. */
static void wildlife(void) {
  static int wx[2] = {1600, 3200}, wy[2] = {1000, 2000}; /* in 1/16 pixels */
  unsigned char i, a = bb_frames >> 2;
  bb_spr(SLOT_PLATE, a % 54 ? SPR_OWL : SPR_OWL_BLINK, 206, 7);
  for (i = 0; i < 2; ++i) {
    a += 90;
    wx[i] = bb_clamp(wx[i] + bb_sin(a) / 8, 320, 4400);
    wy[i] =
      bb_clamp(wy[i] + bb_sin((unsigned char)(a * 2 + 40)) / 8, 400, 2500);
    bb_spr(SLOT_PLATE + 1 + i,
           dusk                      ? SPR_FIREFLIES
           : (bb_frames + i * 3) & 4 ? SPR_BUTTERFLY
                                     : SPR_BUTTERFLY_SHUT,
           wx[i] / 16, wy[i] / 16);
    bb_spr_size(SLOT_PLATE + 1 + i, dusk, dusk);
    if (dusk)
      bb_spr_color(SLOT_PLATE + 1 + i, a & 24 ? BB_YELLOW : BB_ORANGE);
    else if (i)
      bb_spr_color(SLOT_PLATE + 2, BB_CYAN);
  }
}

/* A short new snake, on the row nearest the middle that is clear of rocks from its tail to six steps ahead. */
static void start_life(void) {
  static const signed char rows[7] = {0, 2, -2, 4, -4, 6, -6};
  unsigned char i, k, y = MID_Y;
  bb_spr_all_hide();
  bb_pop_on = 0;
  bb_lights(0); /* or the morning's lawn would show for a moment */
  bb_room(ROOM_MEADOW);
  /* a black line for the score, and the lawn below it */
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  lighten();
  bb_splits_on(2);
  memcpy(lawn, BB_SCREEN, sizeof lawn);
  lay_out();
  for (k = 0; k < 7; ++k) {
    y = MID_Y + rows[k];
    for (i = 0; i < 10 && !rock_at(MID_X - 3 + i, y); ++i);
    if (i == 10) break;
  }
  for (i = 0; i < rocks; ++i) bb_set_tile(rx[i], ry[i], TILE_ROCK);
  settle = 0;
  head_i = START_LEN - 1;
  tail_i = 0;
  slen = START_LEN;
  dir = was = D_RIGHT;
  qlen = 0;
  mttl = shttl = 0;
  run = since_eat = 0;
  step_t = 0;
  set_speed();
  for (i = 0; i < START_LEN; ++i) {
    sx[i] = MID_X - START_LEN + 1 + i;
    sy[i] = y;
    bb_set_tile(sx[i], y,
                i == START_LEN - 1 ? TILE_HEAD
                : i                ? TILE_BODY
                                   : TILE_TAIL + D_RIGHT);
  }
  over_cell(SLOT_HEAD, SPR_HEAD_RIGHT, sx[head_i], y);
  spawn_apple();
  hud();
  bb_lights(1);
  state = PLAY;
}

/* A new tune every other level, the last from the ninth on. */
static void level_music(void) {
  bb_music(level < 9 ? SONG_STROLL + ((level - 1) >> 1) : SONG_FINALE);
}

static void start_game(void) {
  score = 0;
  lives = 3;
  level = 1;
  eaten = 0;
  start_life();
  show_plate();
  level_music();
}

/* The mouse hops to the free cell beside it farthest from a head it sees. */
static void move_mouse(void) {
  unsigned char hx = sx[head_i], hy = sy[head_i];
  unsigned char d, d_best = 4, away = dist(mx, my, hx, hy), nx, ny, n;
  if (hop < hop_frames) ++hop;
  if (hop < hop_frames || away > mouse_sees) return;
  hop = 0;
  for (d = 0; d < 4; ++d) {
    nx = mx + dx[d];
    ny = my + dy[d];
    n = dist(nx, ny, hx, hy);
    if (n <= away || !is_free(nx, ny)) continue;
    away = n;
    d_best = d;
  }
  if (d_best == 4) return;
  mx = mx + dx[d_best];
  my = my + dy[d_best];
}

/* A pickup's sprite, blinking through its last second. */
static void show_item(unsigned char slot, unsigned char img, unsigned int ttl,
                      unsigned char cx, unsigned char cy) {
  if (ttl > 50 || (ttl & 4))
    over_cell(slot, img, cx, cy);
  else
    bb_spr_hide(slot);
}

static unsigned int popped; /* segments of a crashed snake that are gone */

/* The crashed snake goes up in red puffs from its head on, all of it within a second. */
static void pop_snake(void) {
  unsigned char n = 1 + (slen >> 5), i;
  if (pause > CRASH_FRAMES - 13) return;
  bb_spr_hide(SLOT_HEAD);
  for (; n && popped < slen + 3u; --n, ++popped) {
    i = head_i - popped;
    if (popped < slen) bb_set_tile(sx[i], sy[i], TILE_PUFF);
    if (popped > 2)
      clear_cell(sx[(unsigned char)(i + 3)], sy[(unsigned char)(i + 3)]);
  }
}

static void crash(void) {
  unsigned char i, y;
  --lives;
  run = 0;
  bb_sfx(SFX_OUCH);
  hud();
  if (lives) {
    state = CRASHED;
    pause = CRASH_FRAMES;
    popped = 0;
    return;
  }
  state = OVER;
  pause = OVER_FRAMES;
  bb_music(BB_STOP);
  bb_spr_all_hide();
  for (i = 0; i < 40; ++i)
    for (y = 11; y < 18; ++y) bb_set_tile(i, y, 32);
  bb_split_text(2, 11, BB_BLACK, BB_BLACK);
  bb_split(3, 18, light(), BB_BLACK);
  bb_splits_on(4);
  bb_text(15, 12, "GAME  OVER", BB_PINK);
  best = bb_best(13, score, best);
  bb_text(11, 14, "LEVEL", BB_LIGHTGREY);
  bb_score(17, 14, level, 0, BB_WHITE);
  bb_text(21, 14, "LENGTH", BB_LIGHTGREY);
  bb_score(28, 14, slen, 0, BB_WHITE);
  bb_text(14, 16, "PRESS  FIRE", BB_WHITE);
}

/* An apple: points, and what it brings. The head is on it. */
static void eat(void) {
  unsigned char shears;
  if (run < 5) ++run;
  since_eat = 0;
  add_score(level, streak());
  ++eaten;
  shears = eaten == 1 && !(level & 1) && slen > SHEARS_FROM &&
           !shttl; /* slen has the new segment */
  bb_sfx(SFX_EAT);
  if (eaten == MOUSE_EVERY && !mttl) {
    find_free((WIDE + TALL) / 3);
    mx = find_x;
    my = find_y;
    mttl = MOUSE_FRAMES;
    hop = 0;
  }
  if (eaten == APPLES_LEVEL) {
    eaten = 0;
    if (level < 99) ++level;
    set_speed();
    raise_rocks();
    if (level % 3 == 1 && level < 11) lighten();
    show_plate();
    level_music();
    bb_sfx(SFX_LEVEL);
  }
  if (shears) {
    find_free(0);
    shx = find_x;
    shy = find_y;
    shttl = SHEARS_FRAMES;
  }
  spawn_apple();
}

/* One step: the oldest turn asked for, then the new head crashes, collects and eats. */
static void step(void) {
  unsigned char nx, ny, ate, cut;
  if (qlen) {
    dir = q[0];
    q[0] = q[1];
    --qlen;
  }
  nx = sx[head_i] + dx[dir];
  ny = sy[head_i] + dy[dir];
  ate = nx == fx && ny == fy;

  /* the tail's cell is safe: the tail is leaving it; so is a rock that is still settling */
  if ((bb_fget(bb_tile(nx, ny)) & FLAG_SOLID) &&
      !(nx == sx[tail_i] && ny == sy[tail_i]) &&
      !(settle && rock_at(nx, ny) && bb_tile(nx, ny) == TILE_ROCK)) {
    crash();
    return;
  }

  if (mttl && nx == mx && ny == my) {
    add_score(5u * level, 1);
    mttl = 0;
    bb_spr_hide(SLOT_MOUSE);
    bb_sfx(SFX_MOUSE);
  }
  if (shttl && nx == shx && ny == shy) {
    shttl = 0;
    bb_spr_hide(SLOT_SHEARS);
    bb_sfx(SFX_SNIP);
    for (cut = 0; cut < SHEARS_CUT && slen > 3; ++cut) drop_tail();
  }

  if (!ate || slen == MAX_LEN - 1) drop_tail();
  if (slen) bb_set_tile(sx[head_i], sy[head_i], bend(was, dir));
  was = dir;
  ++head_i;
  sx[head_i] = nx;
  sy[head_i] = ny;
  ++slen;
  bb_set_tile(nx, ny, TILE_HEAD);
  over_cell(SLOT_HEAD, SPR_HEAD_UP + dir, nx, ny);
  if (ate) eat();
  if (++since_eat > streak_steps) run = 0;
  hud();
}

static void play(void) {
  unsigned char i;
  read_stick();
  if (mttl) {
    --mttl;
    move_mouse();
    show_item(SLOT_MOUSE, SPR_MOUSE, mttl, mx, my);
  }
  if (shttl) {
    --shttl;
    show_item(SLOT_SHEARS, SPR_SHEARS, shttl, shx, shy);
  }
  if (settle && !--settle) {
    for (i = 0; i < rocks; ++i)
      if (bb_tile(rx[i], ry[i]) == TILE_ROCK)
        bb_set_tile(rx[i], ry[i], TILE_ROCK);
  }

  step_t += 20; /* a frame is 20 ms */
  if (step_t < step_ms) return;
  step_t -= step_ms;
  step();
}

/* The title's snake winds across the lawn after the golden mouse. Each sprite follows the same wave, a little later. */
static void parade(void) {
  unsigned char i, a;
  int x;
  for (i = 0; i < 8; ++i) {
    x = (int)(bb_frames % 480u) - (i ? 12 * i + 28 : 0);
    if (x < 0) x += 480;
    a = x * 3;
    x -= 24;
    if (x < 320)
      bb_spr(i,
             i > 1 ? SPR_LINK
             : i   ? SPR_HEAD_RIGHT
                   : SPR_MOUSE,
             x, 152 + bb_sinr(a, 7));
    else
      bb_spr_hide(i);
  }
}

static void title(void) {
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_LIGHTGREEN, BB_BLACK);
  bb_split_text(2, 4, BB_BLACK, BB_BLACK);
  bb_split(3, 17, BB_LIGHTGREEN, BB_BLACK);
  bb_splits_on(4);
  bb_music(SONG_MEADOW);
  if (best) {
    bb_text(14, 0, "BEST", BB_YELLOW);
    bb_score(19, 0, best, 1, BB_WHITE);
  }
  for (;;) {
    bb_frame();
    parade();
    bb_text(14, 15, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
            BB_LIGHTGREEN);
    if (bb_btnp(BB_FIRE)) break;
  }
}

int main(void) {
  unsigned char i;
  bb_init();
  title();
  start_game();
  for (;;) {
    bb_frame();
    if (state != OVER && !bb_pop_show(SLOT_POINTS, SPR_POINTS))
      bb_spr_hide(SLOT_POINTS);
    if (plate_t) {
      --plate_t;
      for (i = 0; i < 3; ++i) {
        bb_spr_size(SLOT_PLATE + i, 0, 0);
        if (plate_t && state == PLAY)
          bb_spr(SLOT_PLATE + i, SPR_PLATE + i, 124 + i * 24, 66);
        else
          bb_spr_hide(SLOT_PLATE + i);
      }
    } else if (state != OVER)
      wildlife();
    if (state == PLAY)
      play();
    else if (pause) {
      --pause;
      if (state == CRASHED) pop_snake();
    } else if (state == CRASHED)
      start_life();
    else if (bb_btnp(BB_FIRE)) {
      start_game();
    }
  }
}
