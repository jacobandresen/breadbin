/* Kubo - a hero hops over a stair of cubes and lights them all. Kubo, whose rules it keeps
 * (blip-spec's kubo.spec). Made with the Breadbin Studio.
 *
 *   up: up right   right: down right   down: down left   left: up left   (or push the stick into the corner)
 *   fire: stomp, once a stage
 *   whoever starts is hero one; fire on the other joystick lets hero two in at any time */

#ifdef __CC65__
#pragma codesize(                                                              \
  100) /* small rather than quick: there is time to spare in a frame */
#endif
#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbbest.h"

#define SECS(hundredths)                                                       \
  ((hundredths) / 2) /* a frame is 2 hundredths of a second */

#define HOP   SECS(30)
#define THROW SECS(46)
#define REST  3
#define CHORD                                                                  \
  4 /* one way alone waits this long for a second, to make a corner */
#define FALL        SECS(110)
#define CAUGHT      SECS(120)
#define RIDE        SECS(170)
#define SAFE        SECS(200)
#define SQUASH      SECS(18)
#define STUN        SECS(300)
#define LINK        5 /* a lamp's light reaches the next cube */
#define STAR        SECS(700)
#define FIVE        SECS(400) /* from one high five to the next */
#define INTRO       SECS(200)
#define EAGER       SECS(40) /* a hop starts the stage after this long */
#define CLEAR       SECS(340)
#define CLEAR_ON    SECS(160) /* a press goes on after this long */
#define BONUS       SECS(1500)
#define OFFER       SECS(900)
#define OFFER_ON    SECS(80)
#define OVER_ON     SECS(200)

#define DIE_DROP    SECS(100)
#define DIE_BEAT    SECS(78)
#define DIE_HOP     SECS(26)
#define DIE_HOPS    5
#define SHADOW_RISE SECS(100)
#define SHADOW_BEAT SECS(70)
#define SHADOW_FAST                                                            \
  SECS(45) /* its beat when it is more than three hops behind */
#define SHADOW_HOP  SECS(24)
#define SHADOW_LOST SECS(250)
#define BEHIND      4 /* hops behind the hero it rises */
#define MOTH_IN     SECS(120)
#define MOTH_BEAT   SECS(160)
#define MOTH_HOP    SECS(60)
#define GLITCH_SHOW SECS(100)
#define GLITCH_LIFE SECS(350)
#define COMET_SHOW  SECS(120)
#define COMET_STEP  SECS(12)

/* points, in tens */
#define PER_RUN       4 /* new cubes in a run for one more time */
#define MAX_RUN       4
#define PT_BONUS_CUBE 5
#define PT_PERFECT    500
#define PT_STAR       50
#define PT_SHOO       20
#define PT_STUN       10
#define PT_FIVE       10
#define PT_BALLOON    25
#define PT_NO_MISS    100
#define PT_SECOND     2
#define EXTRA_AT    1000 /* the first extra life, then one every EXTRA_EVERY */
#define EXTRA_EVERY 2000

#define LIVES       3
#define AGAIN       5 /* after the last stage they come again from this one */
#define NONE        255

/* The board is 19 wide with a margin, so a cell is one byte: (row + 1) * 19 + column + 1, and a hop adds to it. Cells
 * up to two off the board fall on the margins, where there is never a cube. */
#define WIDE 19
enum { UP_LEFT, UP_RIGHT, DOWN_LEFT, DOWN_RIGHT };
static const unsigned char way[4] = {(unsigned char)-20, (unsigned char)-18, 18,
                                     20};

enum { EMPTY, PLAIN, LAMP, CRACKED, SWITCH, SPRING };
enum { DIE, SHADOW, MOTH, GLITCH, COMET, KINDS };

/* The stages are rooms in MAP, all from "first light" on: a tile for each cube, at the top left, every second column as
 * they stand. The "map ..." tiles are the cubes, and a balloon is a balloon. A room has the stage's name and tip, if it
 * is a bonus stage, and for each kind of danger the seconds to the first and from one's end to the next: 0 for none. */
#define STAGES   (ROOM_COUNT - ROOM_FIRST_LIGHT)
#define MOST_ROW 10
#define MOST_COL 17
static const unsigned char *const foe_first[KINDS] = {
  room_die_first, room_shadow_first, room_moth_first, room_glitch_first,
  room_comet_first};
static const unsigned char *const foe_every[KINDS] = {
  room_die_every, room_shadow_every, room_moth_every, room_glitch_every,
  room_comet_every};

enum { TITLE, INTRO_ST, PLAY, CLEAR_ST, OFFER_ST, OVER };
static unsigned char state;
static unsigned int state_t;

/* ---- the board */

static unsigned char cube[256]; /* what stands in each cell */
static unsigned char marks
  [256]; /* what happened to it: the bits below, over how often a hero landed on it (0 to 2) */
#define LANDED 3
#define IS_LIT 4
#define PASSED 8 /* whole_without's: landed on, stood on */
#define STOOD  16
#define LIT(c) (marks[c] & IS_LIT)
static unsigned char row_of[256], col_of[256];
static unsigned char left,
  row_y[12]; /* where the board is on the screen, in characters */
#define AT_X(c) ((unsigned char)(left + col_of[c] * 2))
#define AT_Y(c) (row_y[row_of[c]])
static unsigned char cells[48],
  cells_n; /* every cell that had a cube, row by row */
static unsigned char total, lit_n, start, rows;
#define STEP                                                                   \
  2 /* a row of cubes is this much lower than the one before, in characters */
static unsigned char balloon[2], balloons; /* their cells, NONE once used */

static unsigned char st;          /* its room */
static unsigned char stage, pace; /* pace: the dangers' speed in twentieths */
static unsigned int stage_t;

static unsigned char link_t[32], link_at[32], link_by[32],
  links;                   /* lamps' light on its way */
static unsigned char star; /* its cell, or NONE */
static unsigned int star_t;
static unsigned char stars, five_t;

/* ---- the heroes */

enum { STAND, HOPPING, FALLING, RIDING, HELD, OUT };
static unsigned char joined[2], mode[2], cell[2], from[2], mt[2], dur[2],
  dir[2];
static unsigned char lives[2], stomp_left[2], squash[2], missed[2], run[2];
static unsigned int score[2], extra_at[2], safe[2], best, best_was;
static unsigned char trail[2][8],
  trail_n[2]; /* the cells landed on lately (a ring of eight) */
static int px[2], py[2], vx[2], vy[2]; /* in 1/64 pixels */
static unsigned char queued[2], held[2], single[2], single_t[2], left_over[2];

/* ---- the dangers, one of each kind at most */

static unsigned char on[KINDS], f_cell[KINDS], f_from[KINDS], f_t[KINDS],
  f_hop[KINDS], stun[KINDS], show[KINDS], rolling[KINDS];
static int fx[KINDS], fy[KINDS], fvx[KINDS], fvy[KINDS];
static unsigned int
  due[KINDS]; /* until the stage's k-th foe comes: twentieths of a frame */
static unsigned char pips, die_way, bites, lost, hunted, beat[KINDS];
static unsigned char path[32], path_at, path_n;
static signed char comet_r, comet_c, comet_d;
static unsigned char comet_left;

static unsigned char pick[48], pick_n;

/* A stage's colours, four in turn: the tops that are not lit, and all the left and the right sides. */
static const unsigned char top_col[4] = {BB_PURPLE, BB_CYAN, BB_PURPLE,
                                         BB_GREEN};
static const unsigned char left_col[4] = {BB_LIGHTBLUE, BB_LIGHTBLUE, BB_PINK,
                                          BB_GREY};
static const unsigned char right_col[4] = {BB_BLUE, BB_BLUE, BB_RED,
                                           BB_DARKGREY};

#define PLAYING(p) (joined[p] && mode[p] != OUT)
static int CELL_X(unsigned char c) {
  return (AT_X(c) * 8 + 4) * 64;
}
static int CELL_Y(unsigned char c) {
  return (AT_Y(c) * 8 - 10) * 64;
}

/* ---- drawing */

static void wipe(unsigned char x, unsigned char y, unsigned char wide,
                 unsigned char high) {
  unsigned char i;
  for (; high; --high, ++y)
    for (i = 0; i < wide; ++i) bb_set_tile(x + i, y, 32);
}

/* Half a cube's top and the start of its side, in 2 x 2 tiles, with the foot of the cube behind it over its edge
 * (they are drawn in TILES); `c` may be a cell without a cube, which has only that foot. */
static void draw_half(unsigned char c, unsigned char right, unsigned char col) {
  static const unsigned char mark[6] = {0, 0, 1, 2, 4, 5};
  unsigned char x = AT_X(c) + right + right, y = AT_Y(c), k = cube[c], t,
                behind = cube[(unsigned char)(c + way[right])];
  if (k) {
    t = mark[k] + (behind ? 7 : 1);
    if (k == CRACKED && marks[c] & LANDED) ++t;
    t = TILE_CUBE + t * 8;
  } else if (behind)
    t = TILE_CUBE;
  else {
    wipe(x, y, 2, 2);
    return;
  }
  if (right) t += 4;
  col += 8; /* multicolour */
  bb_set_tile_col(x, y, t, col);
  bb_set_tile_col(x + 1, y, t + 1, col);
  bb_set_tile_col(x, y + 1, t + 2, col);
  bb_set_tile_col(x + 1, y + 1, t + 3, col);
}

static void draw_top(unsigned char c, unsigned char col) {
  draw_half(c, 0, col);
  draw_half(c, 1, col);
}

static unsigned char colour(unsigned char c) {
  return LIT(c) ? BB_YELLOW : top_col[(stage - 1) & 3];
}

/* A cube as it is now, and the foot it shows in the row below. */
static void show_cube(unsigned char c) {
  unsigned char n = c + way[DOWN_LEFT];
  draw_top(c, colour(c));
  draw_half(n, 1, colour(n));
  n = c + way[DOWN_RIGHT];
  draw_half(n, 0, colour(n));
}

static void draw_balloon(unsigned char i) {
  unsigned char c = balloon[i], x, y, k;
  if (c == NONE) return;
  x = AT_X(c) + 1;
  y = AT_Y(c);
  for (k = 0; k < 4; ++k)
    bb_set_tile_col(x + (k & 1), y + (k >> 1), TILE_BALLOON + k,
                    k > 1 ? BB_WHITE
                    : i   ? BB_CYAN
                          : BB_RED);
}

static void pop_balloon(unsigned char i) {
  wipe(AT_X(balloon[i]) + 1, AT_Y(balloon[i]), 2, 2);
  balloon[i] = NONE;
  --balloons;
}

static unsigned char times(unsigned char p) {
  unsigned char n = run[p] ? (unsigned char)(1 + (run[p] - 1) / PER_RUN) : 1;
  return n > MAX_RUN ? MAX_RUN : n;
}

static unsigned char
  hud_old; /* what of the top lines is to be drawn again: 1 and 2 the heroes, 4 the bar */

static void hud(void) {
  unsigned char p, i, x;
  for (p = 0; p < 2; ++p) {
    if (!(hud_old & (1 << p))) continue;
    hud_old &= ~(1 << p);
    if (p == 0) {
      bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
      bb_score(3, 0, score[0], 1, BB_WHITE);
      if (times(0) > 1) {
        bb_text(10, 0, "X", BB_YELLOW);
        bb_num(11, 0, times(0), 1, BB_YELLOW);
      } else {
        bb_text(10, 0, "  ", BB_BLACK);
      }
      bb_text(34, 1, "STOMP", stomp_left[0] ? BB_ORANGE : BB_DARKGREY);
      if (!joined[1]) {
        for (i = 0; i < 4; ++i)
          bb_set_tile_col((unsigned char)(35 + i), 0,
                          i < 3 || i < lives[0] ? TILE_HEART : 32,
                          i < lives[0] ? BB_RED : BB_DARKGREY);
      }
    } else if (joined[1]) {
      bb_text(21, 0, "P2", BB_LIGHTGREEN);
      bb_num(24, 0, score[1], 5, BB_WHITE);
      bb_text(29, 0, "0", BB_WHITE);
      bb_text(31, 0, "L", BB_LIGHTGREEN);
      bb_num(32, 0, lives[1], 1, BB_WHITE);
      bb_text(34, 0, "P1", BB_ORANGE);
      bb_num(37, 0, lives[0], 1, BB_WHITE);
    }
    return; /* a hero a frame */
  }
  if (hud_old & 4) {
    hud_old = 0;
    bb_text(1, 1, "STAGE", BB_LIGHTGREY);
    bb_score(7, 1, stage, 0, BB_LIGHTGREY);
    x = (unsigned int)lit_n * 12 / total;
    for (i = 0; i < 12; ++i)
      bb_set_tile_col(14 + i, 1, TILE_BAR, i < x ? BB_YELLOW : BB_BROWN);
  }
}

static void say(const char *s, unsigned char y, unsigned char col) {
  unsigned char n = (unsigned char)strlen(s);
  bb_text(0, y, "                                        ", col);
  bb_text((40 - n) / 2, y, s, col);
}

static void say_no_more(void) {
  say("", 23, BB_WHITE);
  say("", 24, BB_WHITE);
}

/* ---- points */

static void pay(unsigned char p, unsigned int tens) {
  score[p] += tens;
  while (score[p] >= extra_at[p] && lives[p]) {
    ++lives[p];
    extra_at[p] += EXTRA_EVERY;
    bb_sfx(SFX_CLEAR);
  }
  hud_old |= 1 << p;
}

/* Points that rise from cell c. */
static void pay_at(unsigned char p, unsigned int tens, unsigned char c,
                   unsigned char color) {
  bb_pop(SPR_POINTS, CELL_X(c) / 64 + 12, CELL_Y(c) / 64 - 2, tens * 10, 1,
         color);
  pay(p, tens);
}

static unsigned char hops_apart(unsigned char a, unsigned char b) {
  unsigned char r =
    row_of[a] > row_of[b] ? row_of[a] - row_of[b] : row_of[b] - row_of[a];
  unsigned char c =
    col_of[a] > col_of[b] ? col_of[a] - col_of[b] : col_of[b] - col_of[a];
  return r > c ? r : c;
}

/* Are the cells one hop apart at most, or side by side? */
static unsigned char near_(unsigned char a, unsigned char b) {
  return (unsigned char)(row_of[a] - row_of[b] + 1) < 3 &&
         (unsigned char)(col_of[a] - col_of[b] + 2) < 5;
}

/* Any of the cells picked, or NONE. */
static unsigned char any_picked(void) {
  return pick_n ? pick[bb_rnd() % pick_n] : NONE;
}

/* ---- the cubes */

static unsigned char light(unsigned char c) {
  static const unsigned char chime[4] = {SFX_LIGHT, SFX_LIGHT_2, SFX_LIGHT_3,
                                         SFX_LIGHT_4};
  if (!cube[c] || LIT(c)) return 0;
  marks[c] |= IS_LIT;
  ++lit_n;
  draw_top(c, BB_YELLOW);
  bb_sfx(chime[(lit_n - 1) & 3]);
  hud_old |= 4;
  return 1;
}

static void darken(unsigned char c) {
  if (!LIT(c)) return;
  marks[c] &= ~IS_LIT;
  --lit_n;
  draw_top(c, colour(c));
  hud_old |= 4;
}

static void light_round(unsigned char c, unsigned char p) {
  unsigned char d, n;
  for (d = 0; d < 4; ++d) {
    n = c + way[d];
    if (!cube[n] || links == sizeof link_t) continue;
    link_t[links] = LINK;
    link_at[links] = n;
    link_by[links] = p;
    ++links;
  }
}

static void run_links(void) {
  unsigned char i = 0, n = links, c, p;
  while (i < n) {
    if (--link_t[i]) {
      ++i;
      continue;
    }
    c = link_at[i];
    p = link_by[i];
    /* the last takes its place; those that a lamp adds now wait behind it */
    --n;
    --links;
    link_t[i] = link_t[n];
    link_at[i] = link_at[n];
    link_by[i] = link_by[n];
    link_t[n] = link_t[links];
    link_at[n] = link_at[links];
    link_by[n] = link_by[links];
    if (!light(c) || !PLAYING(p)) continue;
    pay(p, 1);
    if (cube[c] == LAMP) light_round(c, p);
  }
}

/* Can every cube but `gone` still be landed on, hopping from the start? (In every state these boards can come to, the
 * way back is then open too.) */
#define stands pick /* the same room: no one picks while this runs */
static unsigned char whole_without(unsigned char gone) {
  unsigned char i, d, c, n = 1, covered = 1, s;
  for (i = 0; i < cells_n; ++i) marks[cells[i]] &= ~(PASSED | STOOD);
  stands[0] = start;
  marks[start] |= PASSED | STOOD;
  for (i = 0; i < n; ++i) {
    for (d = 0; d < 4; ++d) {
      s = way[d];
      c = stands[i] + s;
      while (cube[c] == SPRING) c += s + s;
      if (!cube[c] || c == gone) continue;
      if (!(marks[c] & STOOD)) stands[n++] = c;
      if (!(marks[c] & PASSED)) ++covered;
      marks[c] |= PASSED | STOOD;
      for (c = stands[i] + s; cube[c] == SPRING; c += s + s)
        if (!(marks[c] & PASSED)) {
          marks[c] |= PASSED;
          ++covered;
        }
    }
  }
  return covered >= total - 1;
}

/* The hero leaves a cube: a cracked one landed on twice is gone, unless the other hero is on it or the board hangs on it. */
static void leave(unsigned char p) {
  unsigned char c = from[p], o = p ^ 1;
  if (cube[c] != CRACKED || (marks[c] & LANDED) < 2) return;
  if (PLAYING(o) && mode[o] <= HOPPING && cell[o] == c) return;
  if (!whole_without(c)) return;
  if (LIT(c)) --lit_n;
  --total;
  cube[c] = EMPTY;
  show_cube(c);
  bb_sfx(SFX_STOMP);
  hud_old |= 4;
}

/* ---- the heroes */

static unsigned char start_for(unsigned char p) {
  static const unsigned char beside[4] = {20, 18, 2, (unsigned char)-2};
  unsigned char i;
  if (p)
    for (i = 0; i < 4; ++i)
      if (cube[(unsigned char)(start + beside[i])]) return start + beside[i];
  return start;
}

static void remember(unsigned char p, unsigned char c) {
  trail[p][trail_n[p] & 7] = c;
  if (++trail_n[p] == 24) trail_n[p] = 16;
}

static void place(unsigned char p, unsigned char c, unsigned int grace) {
  mode[p] = STAND;
  cell[p] = from[p] = c;
  mt[p] = REST;
  dir[p] = DOWN_RIGHT;
  queued[p] = held[p] = single[p] = NONE;
  squash[p] = 0;
  safe[p] = grace;
  trail_n[p] = 0;
  remember(p, c);
  px[p] = CELL_X(c);
  py[p] = CELL_Y(c);
}

static void go(unsigned char p, unsigned char d, unsigned char far_) {
  unsigned char s = way[d];
  int dx = d & 1 ? 1024 : -1024, dy = (int)(STEP * 512);
  if (d < DOWN_LEFT) dy = -dy;
  from[p] = cell[p];
  cell[p] += s;
  dir[p] = d;
  mt[p] = 0;
  mode[p] = HOPPING;
  if (far_) {
    cell[p] += s;
    dx += dx;
    dy += dy;
  }
  dur[p] = s = far_ ? THROW : HOP;
  vx[p] = dx / s;
  vy[p] = dy / s;
  bb_sfx(far_ ? SFX_CLEAR : SFX_HOP);
}

static void high_five(unsigned char p) {
  unsigned char o = p ^ 1;
  if (!PLAYING(o) || mode[o] != STAND || five_t < FIVE || cell[p] == cell[o] ||
      !near_(cell[p], cell[o]))
    return;
  five_t = 0;
  pay(o, PT_FIVE);
  pay_at(p, PT_FIVE, cell[p], BB_WHITE);
  bb_sfx(SFX_CLEAR);
}

/* The hero is down on a cube: what it does. */
static void settle(unsigned char p) {
  unsigned char c = cell[p], k = cube[c], i, n;
  mode[p] = STAND;
  mt[p] = 0;
  px[p] = CELL_X(c);
  py[p] = CELL_Y(c);
  remember(p, c);
  if (on[SHADOW] && hunted == p && !lost && path_n < sizeof path) {
    path[(path_at + path_n) & 31] = c;
    ++path_n;
  }
  high_five(p);
  if (k == CRACKED && (marks[c] & LANDED) < 2) {
    ++marks[c];
    show_cube(c);
  }
  if (star == c) {
    star = NONE;
    pay_at(p, PT_STAR, c, BB_YELLOW);
    bb_sfx(SFX_CLEAR);
  }
  if (light(c)) {
    if (run[p] < 100) ++run[p];
    pay_at(p, times(p) + (room_bonus[st] ? PT_BONUS_CUBE : 0), c, BB_WHITE);
    if (k == LAMP) light_round(c, p);
  } else if (k != SPRING) {
    run[p] = 0;
    hud_old |= 1 << p;
  }
  if (k == SWITCH) {
    for (i = 0; i < cells_n; ++i) {
      n = cells[i];
      if (n != c && row_of[n] == row_of[c] && cube[n]) darken(n);
    }
    bb_sfx(SFX_STOMP);
  }
  if (k == SPRING) go(p, dir[p], 1);
}

static void clear_dangers(void) {
  memset(on, 0, sizeof on);
}

static void land(unsigned char p) {
  unsigned char c = cell[p], i;
  if (cube[c]) {
    settle(p);
    return;
  }
  mt[p] = 0;
  for (i = 0; i < 2; ++i) {
    if (balloon[i] != c) continue;
    pop_balloon(i);
    mode[p] = RIDING;
    vx[p] = (CELL_X(start) - px[p]) / RIDE;
    vy[p] = (CELL_Y(start) - py[p]) / RIDE;
    bb_sfx(SFX_CLEAR);
    if (on[SHADOW] && hunted == p) {
      lost = SHADOW_LOST;
      path_n = 0;
    }
    return;
  }
  mode[p] = FALLING;
  vx[p] /= 2;
  vy[p] = 0;
  bb_sfx(SFX_FALL);
}

static void into(unsigned char s) {
  state = s;
  state_t = 0;
}

static void lose_life(unsigned char p) {
  unsigned char k;
  missed[p] = 1;
  run[p] = 0;
  --lives[p];
  hud_old |= 1 << p;
  clear_dangers();
  for (k = 0; k < KINDS; ++k)
    due[k] = (foe_first[k][st] < 4 ? foe_first[k][st] : 4) * 1000u;
  if (lives[p]) {
    place(p, start_for(p), SAFE);
    return;
  }
  mode[p] = OUT;
  if (PLAYING(p ^ 1)) return;
  into(OFFER_ST);
  bb_music(BB_STOP);
  say("PRESS FIRE TO GO ON", 23, BB_WHITE);
}

/* By the stick's four bits: the corner it is in, and for one way alone the corner a quarter turn on. */
static const unsigned char corner[16] = {
  NONE, NONE,     NONE,       NONE, NONE, UP_LEFT, DOWN_LEFT, NONE,
  NONE, UP_RIGHT, DOWN_RIGHT, NONE, NONE, NONE,    NONE,      NONE};
static const unsigned char alone[16] = {
  NONE,       UP_RIGHT, DOWN_LEFT, NONE, UP_LEFT, NONE, NONE, NONE,
  DOWN_RIGHT, NONE,     NONE,      NONE, NONE,    NONE, NONE, NONE};

/* The stick as four ways: what is held, and a push kept for the next hop. A stick on its way to a corner passes one way
 * alone, so that waits a moment before it counts; let go sooner, it was a tap. */
static void read_stick(unsigned char p) {
  unsigned char b = (p ? bb_joy2_now : bb_joy1_now) & 15, now = corner[b],
                one = alone[b];
  if (now != NONE)
    single[p] = NONE;
  else if (one != NONE) {
    if (single[p] != one) {
      left_over[p] = held[p] != NONE && single[p] == NONE;
      single[p] = one;
      single_t[p] = 0;
    } else if (single_t[p] < CHORD)
      ++single_t[p];
    if (single_t[p] >= CHORD) now = one;
  } else if (single[p] != NONE) {
    if (single_t[p] < CHORD && !left_over[p]) queued[p] = single[p];
    single[p] = NONE;
  }
  if (now != NONE && now != held[p]) queued[p] = now;
  held[p] = now;
}

#define FIRED(p) ((p) ? bb_btnp2(BB_FIRE) : bb_btnp1(BB_FIRE))

static void stomp(unsigned char p) {
  unsigned char k;
  bb_sfx(SFX_STOMP);
  for (k = 0; k < COMET; ++k) {
    if (!on[k] || rolling[k] || stun[k]) continue;
    if (!near_(f_t[k] * 2 < f_hop[k] ? f_from[k] : f_cell[k], cell[p]))
      continue;
    if (k == GLITCH)
      on[k] = 0;
    else
      stun[k] = STUN;
    pay_at(p, PT_STUN, f_cell[k], BB_YELLOW);
  }
}

static void move_hero(unsigned char p) {
  unsigned char d;
  if (!joined[p]) return;
  read_stick(p);
  ++mt[p];
  if (safe[p]) --safe[p];
  switch (mode[p]) {
  case STAND:
    if (mt[p] > REST) mt[p] = REST;
    if (squash[p]) {
      if (!--squash[p]) stomp(p);
      return;
    }
    if (stomp_left[p] && FIRED(p)) {
      stomp_left[p] = 0;
      squash[p] = SQUASH;
      hud_old |= 1 << p;
      return;
    }
    if (mt[p] < REST) return;
    d = queued[p] != NONE ? queued[p] : held[p];
    queued[p] = NONE;
    if (d == NONE) return;
    go(p, d, 0);
    leave(p);
    return;
  case HOPPING:
    px[p] += vx[p];
    py[p] += vy[p];
    if (mt[p] >= dur[p]) land(p);
    return;
  case FALLING:
    px[p] += vx[p];
    vy[p] += 24;
    if (py[p] < 13000) py[p] += vy[p];
    if (mt[p] < FALL) return;
    if (room_bonus[st])
      place(p, start_for(p), SECS(50));
    else
      lose_life(p);
    return;
  case HELD:
    if (mt[p] >= CAUGHT) lose_life(p);
    return;
  case RIDING:
    px[p] += vx[p];
    py[p] += vy[p];
    if (mt[p] < RIDE) return;
    cell[p] = from[p] = start;
    if (safe[p] < SECS(80)) safe[p] = SECS(80);
    trail_n[p] = 0;
    settle(p);
    return;
  }
}

/* ---- the star */

static void move_star(void) {
  unsigned char i, c, p;
  if (room_bonus[st]) return;
  if (star != NONE) {
    if (!--star_t) star = NONE;
    return;
  }
  if (stars > 1 || (unsigned char)(lit_n * 3u / total) <= stars) return;
  ++stars;
  pick_n = 0;
  for (i = 0; i < cells_n; ++i) {
    c = cells[i];
    if (!cube[c] || cube[c] == SPRING) continue;
    for (p = 0; p < 2; ++p)
      if (PLAYING(p) && hops_apart(c, cell[p]) < 3) break;
    if (p == 2) pick[pick_n++] = c;
  }
  star = any_picked();
  star_t = STAR;
}

/* ---- the dangers */

static unsigned char hero_at(unsigned char c) {
  unsigned char p;
  for (p = 0; p < 2; ++p)
    if (PLAYING(p) && (cell[p] == c || from[p] == c)) return 1;
  return 0;
}

static void enter(unsigned char k, unsigned char c, unsigned char wait) {
  on[k] = 1;
  f_cell[k] = f_from[k] = c;
  f_t[k] = 255;
  f_hop[k] = 0;
  stun[k] = rolling[k] = 0;
  show[k] = wait;
  fx[k] = CELL_X(c);
  fy[k] = CELL_Y(c);
}

/* The comet's cell; off the board there is none (0, where no one is). */
static unsigned char comet_cell(void) {
  if (comet_c < -1 || comet_c > 17 || comet_r > 9) return 0;
  return (comet_r + 1) * WIDE + comet_c + 1;
}

/* Show the comet's way over the board, or take it off. */
static void draw_line(unsigned char shown) {
  unsigned char c = f_cell[COMET], i;
  signed char r0 = comet_r, c0 = comet_c;
  for (i = 0; i < rows; ++i) {
    ++comet_r;
    comet_c += comet_d;
    c = comet_cell();
    if (!cube[c]) continue;
    draw_top(c, shown ? BB_RED : colour(c));
  }
  comet_r = r0;
  comet_c = c0;
}

/* Send a danger in, if there is room for it. */
static unsigned char spawn(unsigned char k) {
  unsigned char i, c, p, top = NONE, some_lit = 0;
  pick_n = 0;
  if (k == SHADOW) {
    for (p = 0; p < 2; ++p)
      if (PLAYING(p) && trail_n[p] > BEHIND) pick[pick_n++] = p;
    if ((p = any_picked()) == NONE) return 0;
    c = trail[p][(trail_n[p] - 1 - BEHIND) & 7];
    if (!cube[c] || hero_at(c)) return 0;
    enter(SHADOW, c, SHADOW_RISE);
    hunted = p;
    lost = 0;
    path_at = 0;
    path_n = BEHIND;
    for (i = 0; i < BEHIND; ++i)
      path[i] = trail[p][(trail_n[p] - BEHIND + i) & 7];
    return 1;
  }
  if (k == MOTH)
    for (i = 0; i < cells_n; ++i)
      if (LIT(cells[i]) && cube[cells[i]] && !hero_at(cells[i]))
        some_lit = IS_LIT;
  for (i = 0; i < cells_n; ++i) {
    c = cells[i];
    if (!cube[c]) continue;
    if (top == NONE) top = row_of[c];
    if (k == DIE && (row_of[c] > top + 1 || hero_at(c))) continue;
    if (k == MOTH && (hero_at(c) || LIT(c) != some_lit)) continue;
    if (k == COMET && row_of[c] != top) continue;
    if (k == GLITCH) {
      for (p = 0; p < 2; ++p)
        if (PLAYING(p) &&
            (hops_apart(c, cell[p]) < 2 || hops_apart(c, from[p]) < 2))
          break;
      if (p < 2) continue;
    }
    pick[pick_n++] = c;
  }
  if ((c = any_picked()) == NONE) return 0;
  switch (k) {
  case DIE:
    enter(k, c, DIE_DROP);
    pips = DIE_HOPS;
    break;
  case MOTH:
    enter(k, c, MOTH_IN);
    break;
  case GLITCH:
    enter(k, c, GLITCH_SHOW);
    bites = GLITCH_LIFE;
    bb_sfx(SFX_HOP);
    break;
  case COMET:
    enter(k, c, COMET_SHOW);
    comet_d = bb_rnd() & 1 ? 1 : -1;
    comet_r = (signed char)(row_of[c] - 2);
    comet_c = (signed char)(col_of[c] - 1 - comet_d);
    comet_left = rows + 2;
    fx[k] -= comet_d * 1024;
    fy[k] -= STEP * 512;
    f_cell[k] = f_from[k] = comet_cell();
    draw_line(1);
    break;
  }
  return 1;
}

static void send(void) {
  static unsigned char k;
  static unsigned int every;
  for (k = 0; k < KINDS; ++k) {
    every = foe_every[k][st] * 1000u;
    if (!every) continue;
    if (on[k]) {
      if (due[k] < every) due[k] = every;
    } else if (due[k] > pace)
      due[k] -= pace;
    else
      due[k] = spawn(k) ? every : 1000;
  }
}

static void hop_foe(unsigned char k, unsigned char c, unsigned char frames_) {
  f_from[k] = f_cell[k];
  f_cell[k] = c;
  f_t[k] = 0;
  f_hop[k] = frames_;
}

/* ...one cube on, the way `d`. */
static void hop_way(unsigned char k, unsigned char d, unsigned char frames_) {
  int dy = (int)(STEP * 512) / frames_;
  hop_foe(k, f_cell[k] + way[d], frames_);
  fvx[k] = (d & 1 ? 1024 : -1024) / frames_;
  fvy[k] = d < DOWN_LEFT ? -dy : dy;
}

/* The die makes up its mind as it lands: a cube below, or over the edge when there is none. */
static void plan_die(void) {
  unsigned char c = f_cell[DIE], l = cube[(unsigned char)(c + way[DOWN_LEFT])],
                r = cube[(unsigned char)(c + way[DOWN_RIGHT])];
  die_way = DOWN_LEFT + (!l == !r ? bb_rnd() & 1 : r != 0);
}

static void move_foe(unsigned char k) {
  unsigned char moving, landed_now, c, d, i;
  if (rolling[k]) {
    if (++rolling[k] > 50) on[k] = 0;
    fy[k] += (int)rolling[k] * 16;
    return;
  }
  if (stun[k]) {
    --stun[k];
    return;
  }
  if (show[k]) {
    if (--show[k]) return;
    f_t[k] = 0;
    if (k == DIE) plan_die();
    if (k == COMET) draw_line(0);
    if (k == GLITCH)
      for (i = 0; i < 2; ++i)
        if (PLAYING(i) && cell[i] == f_cell[k]) on[k] = 0;
    return;
  }
  moving = f_t[k] < f_hop[k];
  if (f_t[k] < 255) ++f_t[k];
  if (moving) {
    fx[k] += fvx[k];
    fy[k] += fvy[k];
  }
  landed_now = moving && f_t[k] >= f_hop[k];
  c = f_cell[k];
  if (landed_now && cube[c]) {
    fx[k] = CELL_X(c);
    fy[k] = CELL_Y(c);
  }
  if (k < MOTH || k == GLITCH) {
    if (!cube[c] && f_t[k] >= f_hop[k]) {
      if (k == DIE)
        rolling[k] = 1;
      else
        on[k] = 0;
      return;
    }
  }
  switch (k) {
  case DIE:
    if (landed_now) {
      --pips;
      plan_die();
      bb_sfx(SFX_HOP);
    }
    if (f_t[k] < beat[DIE]) return;
    if (pips)
      hop_way(k, die_way, DIE_HOP);
    else
      on[k] = 0;
    return;
  case SHADOW:
    if (lost) {
      if (!--lost) on[k] = 0;
      return;
    }
    if (!PLAYING(hunted)) {
      on[k] = 0;
      return;
    }
    if (!path_n || f_t[k] < (path_n > 3 ? beat[COMET] : beat[SHADOW])) return;
    d = path[path_at];
    path_at = (path_at + 1) & 31;
    --path_n;
    hop_foe(k, d, SHADOW_HOP);
    fvx[k] = (CELL_X(d) - fx[k]) / SHADOW_HOP;
    fvy[k] = (CELL_Y(d) - fy[k]) / SHADOW_HOP;
    return;
  case MOTH:
    if (landed_now && cube[c]) darken(c);
    if (f_t[k] < beat[MOTH]) return;
    pick_n = 0;
    for (i = 0; i < 2 && !pick_n; ++i) {
      for (d = 0; d < 4; ++d) {
        c = f_cell[k] + way[d];
        if (cube[c] && (i || LIT(c))) pick[pick_n++] = d;
      }
    }
    if ((d = any_picked()) != NONE) hop_way(k, d, MOTH_HOP);
    return;
  case GLITCH:
    if (!--bites) on[k] = 0;
    return;
  case COMET:
    if (f_t[k] < COMET_STEP) return;
    if (!comet_left) {
      on[k] = 0;
      return;
    }
    --comet_left;
    ++comet_r;
    comet_c += comet_d;
    hop_foe(k, comet_cell(), COMET_STEP);
    fvx[k] = comet_d > 0 ? 1024 / COMET_STEP : -(1024 / COMET_STEP);
    fvy[k] = (int)(STEP * 512) / COMET_STEP;
    return;
  }
}

/* A hero and a danger on one cube, or passing each other from cube to cube. */
static void meet(unsigned char p) {
  unsigned char k, a, at, late = mt[p] * 2 >= dur[p];
  if (mode[p] > HOPPING || !joined[p]) return;
  at = mode[p] == HOPPING && !late ? from[p] : cell[p];
  for (k = 0; k < KINDS; ++k) {
    if (!on[k] || show[k] || rolling[k]) continue;
    a = f_t[k] * 2 < f_hop[k] ? f_from[k] : f_cell[k];
    if (k == MOTH) {
      if ((mode[p] == STAND || late) && a == cell[p]) {
        on[k] = 0;
        pay_at(p, PT_SHOO, cell[p], BB_YELLOW);
        bb_sfx(SFX_CLEAR);
      }
      continue;
    }
    if (safe[p] || stun[k] || (k == SHADOW && lost)) continue;
    if (a != at && !(mode[p] == HOPPING && f_t[k] < f_hop[k] &&
                     from[p] == f_cell[k] && cell[p] == f_from[k]))
      continue;
    mode[p] = HELD;
    mt[p] = 0;
    squash[p] = 0;
    bb_sfx(SFX_FALL);
    return;
  }
}

static void stage_music(void) {
  bb_music(stage < 4   ? SONG_HOPSCOTCH
           : stage < 7 ? SONG_NIGHTLIGHT
                       : SONG_CIRCUIT);
}

/* ---- the stages */

static void load_stage(void) {
  unsigned char i = stage - 1, lap = 0, r, c, n, lo = 255, hi = 0, x0, y0, k;
  const unsigned char *m;
  static const unsigned char beats[KINDS] = {DIE_BEAT, SHADOW_BEAT, MOTH_BEAT,
                                             0, SHADOW_FAST};
  while (i >= STAGES) {
    i -= STAGES - AGAIN;
    ++lap;
  }
  st = ROOM_FIRST_LIGHT + i;
  pace = 20 + 3 * lap;
  /* beat[COMET] is the shadow's when it hurries: a comet keeps its own step on every lap */
  for (k = 0; k < KINDS; ++k) beat[k] = beats[k] * 20u / pace;
  bb_spr_all_hide();
  bb_room(ROOM_BOARD);
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 2, BB_BLACK, BB_BLACK, left_col[(stage - 1) & 3],
              right_col[(stage - 1) & 3]);
  bb_split_text(2, 23, BB_BLACK, BB_BLACK);
  bb_splits_on(3);
  stage_music();
  memset(cube, 0, sizeof cube);
  memset(marks, 0, sizeof marks);
  bb_room_get(st, BB_SPARE);
  rows = 0;
  for (r = 0, m = BB_SPARE; r < MOST_ROW; ++r, m += 40)
    for (c = 0; c < MOST_COL; ++c) {
      if (m[c] == ' ') continue;
      if (c < lo) lo = c;
      if (c > hi) hi = c;
      rows = r + 1;
    }
  x0 = 18 - lo - hi;
  y0 = 3 + (20 - rows * STEP) / 2;
  cells_n = total = balloons = lit_n = links = stars = 0;
  balloon[0] = balloon[1] = star = NONE;
  clear_dangers();
  left = x0 - 2; /* row_of and col_of count the margin */
  for (r = 0; r <= rows; ++r) row_y[r + 1] = y0 + r * STEP;
  for (r = 0, m = BB_SPARE; r < rows; ++r, m += 40)
    for (c = 0; c < MOST_COL; ++c) {
      if (m[c] == ' ' || cells_n == sizeof cells) continue;
      n = (r + 1) * WIDE + c + 1;
      switch (m[c]) {
      case TILE_BALLOON:
        if (balloons == 2) continue;
        balloon[balloons] = n;
        draw_balloon(balloons);
        ++balloons;
        continue;
      case TILE_MAP_START:
        start = n; /* fall through */
      default:
        cube[n] = PLAIN;
        break;
      case TILE_MAP_LAMP:
        cube[n] = LAMP;
        break;
      case TILE_MAP_CRACKED:
        cube[n] = CRACKED;
        break;
      case TILE_MAP_SWITCH:
        cube[n] = SWITCH;
        break;
      case TILE_MAP_SPRING:
        cube[n] = SPRING;
        break;
      }
      cells[cells_n++] = n;
      ++total;
      show_cube(n);
    }
  for (k = 0; k < KINDS; ++k) due[k] = foe_first[k][st] * 1000u;
  stage_t = 0;
  for (k = 0; k < 2; ++k) {
    run[k] = missed[k] = 0;
    stomp_left[k] = 1;
    if (joined[k] && lives[k]) place(k, start_for(k), 0);
  }
  say(room_name[st], 23, BB_CYAN);
  say(room_tip[st], 24, BB_LIGHTGREY);
  hud_old = 7;
  into(INTRO_ST);
}

static void begin(unsigned char p) {
  joined[p] = 1;
  lives[p] = LIVES;
  score[p] = 0;
  extra_at[p] = EXTRA_AT;
  run[p] = missed[p] = 0;
  stomp_left[p] = 1;
  hud_old |= 1 << p;
}

static void new_game(void) {
  begin(0);
  joined[1] = 0;
  mode[1] = OUT;
  five_t = FIVE;
  stage = 1;
  load_stage();
}

/* Going on after the last life: the board as it is, all lives and no points. */
static void go_on(unsigned char p) {
  unsigned char s = stomp_left[p];
  begin(p);
  stomp_left[p] = s;
  missed[p] = 1;
  place(p, start_for(p), SAFE);
}

static void maybe_join(void) {
  if (joined[1] || !bb_join2()) return;
  begin(1);
  place(1, start_for(1), SAFE);
  bb_text(24, 0, "               ", BB_WHITE);
  bb_sfx(SFX_CLEAR);
}

/* The board that says CLEAR! is painted in the room "clear", in the middle, and under it comes what the stage paid each hero, line after line. */
#define BOARD_X 5
#define BOARD_Y 4
#define BOARD_W 30
#define BOARD_H 10
#define PAID    3
static const char *const paid_for[PAID] = {"BALLOONS", "SPEED", "NO MISS"};
static unsigned int paid[PAID]; /* in tens */

static void show_board(void) {
  const unsigned char *from = BB_SPARE + BOARD_Y * 40 + BOARD_X;
  unsigned char x, y;
  bb_spr_all_hide();
  bb_room_get(ROOM_CLEAR, BB_SPARE);
  for (y = BOARD_Y; y < BOARD_Y + BOARD_H; ++y, from += 40 - BOARD_W)
    for (x = BOARD_X; x < BOARD_X + BOARD_W; ++x) bb_set_tile(x, y, *from++);
}

static void show_paid(unsigned char i) {
  unsigned char p, y = 10, k;
  for (k = 0; k < i; ++k)
    if (paid[k]) ++y;
  if (!paid[i]) {
    if (y == 10 && i == PAID - 1) bb_text(16, 10, "NO BONUS", BB_WHITE);
    return;
  }
  bb_text(9, y, room_bonus[st] ? "PERFECT" : paid_for[i], BB_YELLOW);
  for (p = 0; p < 2; ++p)
    if (PLAYING(p) && !(i == 2 && missed[p]))
      bb_score(19 + p * 7, y, paid[i], 1, p ? BB_CYAN : BB_WHITE);
}

static void clear_stage(void) {
  unsigned char p, perfect = room_bonus[st] && lit_n == total, left = 0;
  unsigned int tens, par = total * 50u;
  into(CLEAR_ST);
  bb_sfx(SFX_CLEAR);
  clear_dangers();
  star = NONE;
  if (!room_bonus[st] && par > stage_t) left = (par - stage_t) / 50;
  paid[0] = perfect ? PT_PERFECT : room_bonus[st] ? 0 : balloons * PT_BALLOON;
  paid[1] = left * PT_SECOND;
  paid[2] = 0;
  for (p = 0; p < 2; ++p) {
    if (!PLAYING(p)) continue;
    tens = paid[0] + paid[1];
    if (!room_bonus[st] && !missed[p]) tens += paid[2] = PT_NO_MISS;
    pay(p, tens);
    if (mode[p] != STAND) place(p, start_for(p), 0);
  }
}

static void play(void) {
  unsigned char k;
  maybe_join();
  move_hero(0);
  move_hero(1);
  if (state != PLAY) return;
  ++stage_t;
  if (five_t < FIVE) ++five_t;
  if (room_bonus[st] && stage_t >= BONUS) {
    clear_stage();
    return;
  }
  run_links();
  move_star();
  send();
  for (k = 0; k < KINDS; ++k)
    if (on[k]) move_foe(k);
  meet(0);
  meet(1);
  if (lit_n != total || links) return;
  /* who is falling or caught loses that life first */
  for (k = 0; k < 2; ++k)
    if (joined[k] && (mode[k] == FALLING || mode[k] == HELD)) return;
  clear_stage();
}

/* While hero p's stick is held, the cube it will come down on, or a cross over
 * thin air; on the first stage, one who only waits is shown the four ways to
 * hop: in `slot`, the other hero's when that one isn't playing. */
static void show_landing(unsigned char slot, unsigned char p) {
  static unsigned char waits;
  unsigned char c = cell[p], d = queued[p] != NONE ? queued[p] : held[p];
  if (d != NONE || mode[p] != STAND || state != PLAY) waits = 0;
  if (stage == 1 && d == NONE && mode[p] == STAND && state == PLAY) {
    if (waits < 125) {
      ++waits;
    } else {
      d = bb_frames >> 4 & 3;
      c += way[d];
      bb_spr_size(slot, 0, 0);
      bb_spr(slot, SPR_WAY + d, px[p] / 64 + (d & 1 ? 20 : -20),
             py[p] / 64 + (d & 2 ? 18 : -14));
      if (!cube[c] && balloon[0] != c && balloon[1] != c)
        bb_spr_color(slot, BB_RED);
      return;
    }
  }
  if (!PLAYING(p) || d == NONE || !cube[c] || state != PLAY ||
      (mode[p] != STAND && (mode[p] != HOPPING || cube[c] == SPRING))) {
    bb_spr_hide(slot);
    return;
  }
  d = way[d];
  for (c += d; cube[c] == SPRING;) c += d + d;
  bb_spr_size(slot, 1, 0);
  bb_spr(slot,
         cube[c] || balloon[0] == c || balloon[1] == c ? SPR_LANDING
                                                       : SPR_NOWHERE,
         CELL_X(c) / 64 - 12, CELL_Y(c) / 64 + 10);
  if (bb_frames & 8 && cube[c]) bb_spr_color(slot, BB_LIGHTGREY);
}

static void show_sprites(void) {
  static const unsigned char image[KINDS] = {SPR_DIE_1, SPR_SHADOW, SPR_DIMMER,
                                             SPR_GLITCH, SPR_COMET};
  unsigned char p, k, t, up, blink = bb_frames & 4, spare = 0;
  int y;
  for (p = 0; p < 2; ++p) {
    if (!PLAYING(p)) {
      spare = p;
      show_landing(p, p ^ 1);
      continue;
    }
    bb_spr_size(p, 0, 0);
    if ((safe[p] && blink && mode[p] != RIDING) || (mode[p] == HELD && blink)) {
      spare = p;
      bb_spr_hide(p);
      continue;
    }
    up = 0;
    if (mode[p] == HOPPING) {
      t = mt[p];
      up = (unsigned char)(t * (dur[p] - t)) >> 2;
    } else if (mode[p] == RIDING)
      up = (bb_frames >> 3) & 3;
    y = py[p] / 64 - up;
    if (squash[p]) y += 3;
    if (y > 199) {
      bb_spr_hide(p);
      continue;
    }
    bb_spr(p, p ? SPR_KUBO_2 : SPR_KUBO, px[p] / 64, y);
  }
  for (k = 0; k < KINDS; ++k) {
    if (!on[k] ||
        ((show[k] || stun[k] || (k == SHADOW && lost)) && blink && k != DIE)) {
      spare = k + 2;
      bb_spr_hide(k + 2);
      continue;
    }
    y = fy[k] / 64;
    if (show[k] && (k == DIE || k == MOTH)) y -= show[k];
    if (f_t[k] < f_hop[k] && k != COMET && !stun[k]) {
      t = f_t[k];
      y -= (unsigned int)(t * (f_hop[k] - t)) >> 3;
    }
    if (y < 0 || y > 199) {
      bb_spr_hide(k + 2);
      continue;
    }
    t = image[k];
    if (k == DIE && pips) t += pips - 1; /* its spots: the hops it has left */
    bb_spr(k + 2, t, fx[k] / 64, y);
  }
  if (star == NONE || (star_t < 100 && blink))
    bb_spr_hide(7);
  else
    bb_spr(7, SPR_STAR, CELL_X(star) / 64, CELL_Y(star) / 64 + 2);
  if (star == NONE) spare = 7;
  if (spare && bb_pop_show(spare, SPR_POINTS)) bb_spr_size(spare, 0, 0);
}

/* The title's little stair: the cells the hero hops over, lighting them. */
static const unsigned char tour[8] = {WIDE + 3,     WIDE * 2 + 2, WIDE * 3 + 1,
                                      WIDE * 2 + 2, WIDE * 3 + 3, WIDE * 2 + 4,
                                      WIDE * 3 + 5, WIDE * 2 + 4};
#define TOUR_BEAT 25

static void title(void) {
  unsigned char i;
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 10, BB_BLACK, BB_BLACK, left_col[0], right_col[0]);
  bb_split_text(2, 18, BB_BLACK, BB_BLACK);
  bb_splits_on(3);
  bb_music(SONG_TWINKLE);
  if (best) {
    bb_text(15, 1, "BEST", BB_YELLOW);
    bb_score(20, 1, best, 1, BB_WHITE);
  }
  memset(cube, 0, sizeof cube);
  memset(marks, 0, sizeof marks);
  stage = 1;
  left = 12;
  for (i = 0; i < 4; ++i) row_y[i + 1] = 10 + i * STEP;
  for (i = 0; i < 8; ++i) cube[tour[i]] = PLAIN;
  for (i = 0; i < 8; ++i) show_cube(tour[i]);
  into(TITLE);
}

static void title_tour(void) {
  unsigned char at = (unsigned char)(state_t / TOUR_BEAT) & 7,
                t = (unsigned char)(state_t % TOUR_BEAT), a = tour[at],
                b = tour[(at + 1) & 7], i;
  if (t == 1) {
    if (at == 0)
      for (i = 1; i < 8; ++i) {
        marks[tour[i]] = 0;
        draw_top(tour[i], colour(tour[i]));
      }
    marks[a] = IS_LIT;
    draw_top(a, BB_YELLOW);
  }
  t = t > 10 ? t - 10 : 0;
  bb_spr(0, SPR_KUBO, (CELL_X(a) + (CELL_X(b) - CELL_X(a)) / 15 * t) / 64,
         (CELL_Y(a) + (CELL_Y(b) - CELL_Y(a)) / 15 * t) / 64 -
           ((unsigned char)(t * (15 - t)) >> 2));
}

int main(void) {
  unsigned char i, any, row, col;
  bb_init();
  for (i = row = col = 0; i < 255; ++i) {
    row_of[i] = row;
    col_of[i] = col;
    if (++col == WIDE) {
      col = 0;
      ++row;
    }
  }
  title();
  for (;;) {
    bb_frame();
    ++state_t;
    any = bb_btnp(BB_FIRE) != 0;
    switch (state) {
    case TITLE:
      bb_text(14, 19, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
              BB_WHITE);
      title_tour();
      if (any) {
        bb_player_one();
        new_game();
      }
      break;
    case INTRO_ST:
      maybe_join();
      read_stick(0);
      if (joined[1]) read_stick(1);
      if (state_t < INTRO &&
          (state_t < EAGER ||
           (queued[0] == NONE && held[0] == NONE &&
            (!joined[1] || (queued[1] == NONE && held[1] == NONE)))))
        break;
      say_no_more();
      into(PLAY);
      break;
    case PLAY:
      play();
      break;
    case CLEAR_ST:
      /* a ripple of light over the board */
      if (state_t <= cells_n) {
        if (cube[cells[state_t - 1]]) draw_top(cells[state_t - 1], BB_WHITE);
      }
      if (state_t > 20 && state_t <= (unsigned int)(cells_n + 20))
        draw_top(cells[state_t - 21], colour(cells[state_t - 21]));
      i = (unsigned char)state_t - cells_n - 20;
      if (state_t < 200) {
        if (i == 5) show_board();
        if (i == 20 || i == 35 || i == 50) show_paid((i - 20) / 15);
      }
      if (state_t < CLEAR && !(any && state_t >= CLEAR_ON)) break;
      ++stage;
      load_stage();
      break;
    case OFFER_ST:
      bb_num(19, 24, (OFFER + 49 - state_t) / 50, 1, BB_YELLOW);
      if (state_t == 1) {
        best_was = best;
        for (i = 0; i < 2; ++i)
          if (score[i] > best) best = score[i];
      }
      if (any && state_t >= OFFER_ON) {
        for (i = 0; i < 2; ++i)
          if (joined[i]) go_on(i);
        say_no_more();
        stage_music();
        into(PLAY);
      } else if (state_t >= OFFER) {
        say("GAME OVER", 23, BB_RED);
        say("", 24, BB_WHITE);
        bb_best(24, best, best_was);
        into(OVER);
      }
      break;
    case OVER:
      if (state_t < OVER_ON) break;
      if (any) {
        bb_player_one();
        new_game();
      }
      break;
    }
    if (state != TITLE) {
      hud();
      if (state != CLEAR_ST || state_t < cells_n + 25u) show_sprites();
    }
  }
}
