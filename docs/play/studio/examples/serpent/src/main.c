/* Serpent - a snake that grows through a meadow.
 * Made with the breadbin Studio.
 *
 *   joystick 4-way  steer       fire  start
 *
 * The rules are blip's (blip-spec's serpent.spec), played on a wider meadow. Eat apples to grow; every 5 raise the
 * level, which is faster and has its own rocks. A golden mouse runs from you and pays five apples; shears trim a long
 * tail. */

#include "bb.h"
#include "assets.h"

#define MAX_LEN     256 /* ring buffer size (power of 2 for & 255) */
#define SLOT_MOUSE  0
#define SLOT_SHEARS 1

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
#define LEFT  1
#define TOP   2
#define WIDE  38
#define TALL  22
#define MID_X 20
#define MID_Y 13

enum { PLAY, CRASHED, OVER };

/* The rocks of levels 2 to 6, then round again: each as x, y from the middle. */
static const signed char plus[] = {-1, 0, 0, 0, 1, 0, 0, -1, 0, 1};
static const signed char ring[] = {-1, -1, 0,  -1, 1, -1, -1, 0,
                                   1,  0,  -1, 1,  0, 1,  1,  1};
static const signed char walls[] = {-4, -3, -4, -1, -4, 1, -4, 3,
                                    4,  -3, 4,  -1, 4,  1, 4,  3};
static const signed char corners[] = {-7, -7, -6, -7, -7, -6, -6, -6, 6, -7, 7,
                                      -7, 6,  -6, 7,  -6, -7, 6,  -6, 6, -7, 7,
                                      -6, 7,  6,  6,  7,  6,  6,  7,  7, 7};
static const signed char cross[] = {-8, -8, -6, -6, -4, -4, 4,  4,
                                    6,  6,  8,  8,  -8, 8,  -6, 6,
                                    -4, 4,  4,  -4, 6,  -6, 8,  -8};
static const signed char *const layouts[5] = {plus, ring, walls, corners,
                                              cross};
static const unsigned char layout_n[5] = {5, 8, 8, 16, 12};

static unsigned char sx[MAX_LEN], sy[MAX_LEN];
static unsigned char head_i, tail_i, slen;
static unsigned char dir, qlen, q[2];
static unsigned char fx, fy;      /* apple cell */
static unsigned char mx, my, hop; /* golden mouse, and frames since it hopped */
static unsigned char shx, shy;    /* shears */
static unsigned int mttl, shttl; /* frames the mouse and the shears have left */
static unsigned char rx[16], ry[16], rocks,
  settle; /* settle: frames until new rocks are solid */
static unsigned char lives, level, eaten, run, since_eat, step_ms, step_t;
static unsigned char state, pause;
static unsigned int score, best;

/* What the latest apple in a run of quick ones was multiplied by. */
static unsigned char streak(void) {
  return run > 5 ? 5 : run ? run : 1;
}

static void add_score(unsigned int n) {
  score = score > 65535u - n ? 65535u : score + n;
}

static void hud(void) {
  unsigned char i;
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_num(3, 0, score, 5, BB_WHITE);
  bb_text(9, 0, "X", BB_YELLOW);
  bb_num(10, 0, streak(), 1, BB_YELLOW);
  bb_text(16, 0, "LEVEL", BB_LIGHTGREY);
  bb_num(22, 0, level, 2, BB_WHITE);
  for (i = 0; i < 3; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, i < lives ? TILE_HEART : 32,
                    i < lives ? BB_RED : BB_BLACK);
  }
}

static unsigned char dist(unsigned char ax, unsigned char ay, unsigned char bx,
                          unsigned char by) {
  return (unsigned char)((ax > bx ? ax - bx : bx - ax) +
                         (ay > by ? ay - by : by - ay));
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

static void spawn_apple(void) {
  find_free(0);
  fx = find_x;
  fy = find_y;
  bb_set_tile(fx, fy, TILE_APPLE);
}

static unsigned char meadow_tile(unsigned char cx, unsigned char cy) {
  unsigned char h =
    (unsigned char)((cx * 5 + cy * 7 + ((cx >> 1) ^ (cy >> 1)) * 3) & 15);
  if (cy == 2) return TILE_SHADE;
  if (h < 4) return TILE_GRASS;
  if (((unsigned int)cx * 7 + (unsigned int)cy * 13) % 29 == 0)
    return TILE_FLOWER;
  if (h < 11) return TILE_TUFT;
  return 32;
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
  bb_set_tile(cx, cy, meadow_tile(cx, cy));
}

static void drop_tail(void) {
  clear_cell(sx[tail_i], sy[tail_i]);
  ++tail_i;
  --slen;
}

/* The level's rocks, as a list. */
static void lay_out(void) {
  unsigned char i, k;
  const signed char *p;
  rocks = 0;
  if (level < 2) return;
  k = (unsigned char)((level - 2) % 5);
  p = layouts[k];
  rocks = layout_n[k];
  for (i = 0; i < rocks; ++i) {
    rx[i] = (unsigned char)(MID_X + *p++);
    ry[i] = (unsigned char)(MID_Y + *p++);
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
    bb_set_tile_col(cx, cy, TILE_ROCK, BB_LIGHTGREY);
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

static void read_stick(void) {
  if (bb_btn(BB_UP)) queue_dir(D_UP);
  if (bb_btn(BB_DOWN)) queue_dir(D_DOWN);
  if (bb_btn(BB_LEFT)) queue_dir(D_LEFT);
  if (bb_btn(BB_RIGHT)) queue_dir(D_RIGHT);
}

static void set_speed(void) {
  unsigned int quicker = (unsigned int)(level - 1) * level_ms;
  step_ms = quicker > (unsigned int)(start_ms - min_ms)
              ? min_ms
              : (unsigned char)(start_ms - quicker);
}

/* A short new snake, on the row nearest the middle that is clear of rocks from its tail to six steps ahead. */
static void start_life(void) {
  static const signed char rows[7] = {0, 2, -2, 4, -4, 6, -6};
  unsigned char i, k, y = MID_Y;
  bb_spr_all_hide();
  bb_room(ROOM_MEADOW);
  /* VIC-II split: black HUD on row 0, sunny light-green meadow below! */
  bb_split(0, 0, BB_BLACK, BB_GREEN);
  bb_split(1, 1, BB_LIGHTGREEN, BB_GREEN);
  bb_splits_on(2);
  lay_out();
  for (k = 0; k < 7; ++k) {
    y = (unsigned char)(MID_Y + rows[k]);
    for (i = 0; i < 10 && !rock_at(MID_X - 3 + i, y); ++i);
    if (i == 10) break;
  }
  for (i = 0; i < rocks; ++i) bb_set_tile(rx[i], ry[i], TILE_ROCK);
  settle = 0;
  head_i = START_LEN - 1;
  tail_i = 0;
  slen = START_LEN;
  dir = D_RIGHT;
  qlen = 0;
  mttl = shttl = 0;
  run = since_eat = 0;
  step_t = 0;
  set_speed();
  for (i = 0; i < START_LEN; ++i) {
    sx[i] = MID_X - START_LEN + 1 + i;
    sy[i] = y;
    bb_set_tile(sx[i], y, i == START_LEN - 1 ? TILE_HEAD : TILE_BODY);
  }
  spawn_apple();
  hud();
  state = PLAY;
}

static void start_game(void) {
  score = 0;
  lives = 3;
  level = 1;
  eaten = 0;
  start_life();
}

/* The mouse hops to the free cell beside it farthest from a head it sees. */
static void move_mouse(void) {
  unsigned char hx = sx[head_i], hy = sy[head_i];
  unsigned char d, d_best = 4, away = dist(mx, my, hx, hy), nx, ny, n;
  if (hop < hop_frames) ++hop;
  if (hop < hop_frames || away > mouse_sees) return;
  hop = 0;
  for (d = 0; d < 4; ++d) {
    nx = (unsigned char)(mx + dx[d]);
    ny = (unsigned char)(my + dy[d]);
    n = dist(nx, ny, hx, hy);
    if (n <= away || !is_free(nx, ny)) continue;
    away = n;
    d_best = d;
  }
  if (d_best == 4) return;
  mx = (unsigned char)(mx + dx[d_best]);
  my = (unsigned char)(my + dy[d_best]);
}

/* A pickup's sprite, blinking through its last second. */
static void show_item(unsigned char slot, unsigned char img, unsigned int ttl,
                      unsigned char cx, unsigned char cy) {
  if (ttl > 50 || (ttl & 4))
    bb_spr(slot, img, cx * 8, cy * 8);
  else
    bb_spr_hide(slot);
}

static void crash(void) {
  --lives;
  run = 0;
  bb_sfx(SFX_OUCH);
  hud();
  if (lives) {
    state = CRASHED;
    pause = CRASH_FRAMES;
    return;
  }
  state = OVER;
  pause = OVER_FRAMES;
  if (score > best) best = score;
  bb_music(BB_STOP);
  bb_text(15, 12, "GAME  OVER", BB_RED);
  bb_text(14, 15, "PRESS  FIRE", BB_WHITE);
}

/* An apple: points, and what it brings. The head is on it. */
static void eat(void) {
  unsigned char shears;
  if (run < 5) ++run;
  since_eat = 0;
  add_score(10u * level * streak());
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
    bb_music((unsigned char)((level - 1) & 3));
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
  nx = (unsigned char)(sx[head_i] + dx[dir]);
  ny = (unsigned char)(sy[head_i] + dy[dir]);
  ate = nx == fx && ny == fy;

  /* the tail's cell is safe: the tail is leaving it; so is a rock that is still settling */
  if ((bb_fget(bb_tile(nx, ny)) & FLAG_SOLID) &&
      !(nx == sx[tail_i] && ny == sy[tail_i]) &&
      !(settle && rock_at(nx, ny) && bb_tile(nx, ny) == TILE_ROCK)) {
    crash();
    return;
  }

  if (mttl && nx == mx && ny == my) {
    add_score(50u * level);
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
  if (slen) bb_set_tile(sx[head_i], sy[head_i], TILE_BODY);
  ++head_i;
  sx[head_i] = nx;
  sy[head_i] = ny;
  ++slen;
  bb_set_tile(nx, ny, TILE_HEAD);
  if (ate) eat();
  if (++since_eat > streak_steps) run = 0;
  hud();
}

static void play(void) {
  unsigned char i;
  read_stick();
  /* C64 Trick: VIC-II charset animation sways every meadow grass tile in 20 cycles. */
  if ((bb_frames & 31) == 0) bb_char_scroll_left(TILE_GRASS);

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

static void title(void) {
  bb_splits_clear();
  bb_colors(BB_GREEN, BB_BLACK, BB_BLACK, BB_WHITE);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_music(SONG_STROLL);
  if (best) {
    bb_text(14, 19, "BEST", BB_YELLOW);
    bb_num(19, 19, best, 5, BB_WHITE);
  }
  for (;;) {
    bb_frame();
    bb_text(14, 21, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
            BB_LIGHTGREEN);
    if (bb_btnp(BB_FIRE)) break;
  }
}

int main(void) {
  bb_init();
  title();
  start_game();
  for (;;) {
    bb_frame();
    if (state == PLAY)
      play();
    else if (pause)
      --pause;
    else if (state == CRASHED)
      start_life();
    else if (bb_btnp(BB_FIRE)) {
      bb_music(SONG_STROLL);
      start_game();
    }
  }
}
