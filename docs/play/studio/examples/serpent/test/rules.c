/* Serpent's rules (blip-spec's serpent.spec) played on the game. */
#include "spec.h"
#include "game.h"

static const int pads[5] = {0, BB_UP, BB_RIGHT, BB_DOWN, BB_LEFT};
static long clock0;
static unsigned char put_x, put_y; /* where the mouse was put */

/* Run on to the end of the next step, or a crash. */
static void one_step(void) {
  int h = head_i, s = state, n = 0;
  while (head_i == h && state == s) {
    frames(1);
    if (++n > 100) broken("the snake does not step");
  }
}

static void put_apple(int cx, int cy) {
  if (bb_tile(fx, fy) == TILE_APPLE) clear_cell(fx, fy);
  fx = (unsigned char)cx;
  fy = (unsigned char)cy;
  if (!(bb_fget(bb_tile(fx, fy)) & FLAG_SOLID)) bb_set_tile(fx, fy, TILE_APPLE);
}

/* The apple out of the way, in a corner the snake does not visit. */
static void clear_way(void) {
  put_apple(LEFT, TOP);
}

static int ahead_x(int k) {
  return sx[head_i] + dx[dir] * k;
}
static int ahead_y(int k) {
  return sy[head_i] + dy[dir] * k;
}

static void lift_snake(void) {
  while (slen) drop_tail();
}

/* Cell `i` of a snake `len` long, the head being 0. */
static void lay_cell(int len, int i, int cx, int cy) {
  tail_i = 0;
  head_i = (unsigned char)(len - 1);
  slen = (unsigned char)len;
  sx[len - 1 - i] = (unsigned char)cx;
  sy[len - 1 - i] = (unsigned char)cy;
  bb_set_tile((unsigned char)cx, (unsigned char)cy, i ? TILE_BODY : TILE_HEAD);
}

/* A snake `len` long, its body back and forth over the rows below the head. */
static void lay(int len) {
  int i, x = sx[head_i], y = sy[head_i], w = x - LEFT + 1;
  lift_snake();
  for (i = 0; i < len; ++i)
    lay_cell(len, i, (i / w) % 2 ? LEFT + i % w : x - i % w, y + i / w);
}

static void turn(int v) {
  tap(1, pads[v]);
}

/* How many meals, on average, a snake has from this level on that makes straight for each, across and then up or down, and
 * looks at nothing else. */
static double straight_for_meals(void) {
  int i, n, x, y, len, across, up_down, back, want, meals = 0, at = level;
  for (i = 0; i < 40; ++i) {
    level = (unsigned char)at;
    lives = 3;
    start_life();
    state = PLAY;
    for (n = 0; state == PLAY && n < 5000; ++n) {
      x = sx[head_i], y = sy[head_i], len = slen;
      across = fx > x ? 1 : 3;
      up_down = fy > y ? 2 : 0;
      back = (dir + 2) % 4;
      want = (fx != x && across != back) || (fy != y && up_down == back)
               ? across
               : up_down;
      if (want != dir) turn(want + 1);
      one_step();
      meals += slen > len;
    }
  }
  return meals / 40.0;
}

void spec_start(void) {
  tap(1, BB_FIRE);
  clock0 = bb_frames;
  clear_way();
}

const Tuned spec_tuned[] = {TUNED("quick steps", streak_steps, 1),
                            TUNED("mouse stays", mouse_frames, 50),
                            TUNED("meals a level", apples_a_level, 1),
                            {0}};

int spec_given(const char *words, double v) {
  if (IS("level")) {
    level = (unsigned char)v;
    start_life();
  } else if (IS("lives"))
    lives = (unsigned char)v;
  else if (IS("length"))
    lay((int)v);
  else if (IS("mouse")) {
    mttl = mouse_frames;
    mx = LEFT;
    my = TOP + TALL - 1;
    hop = 0;
  } else if (IS("mouse ahead")) {
    mttl = mouse_frames;
    hop = 0;
    mx = put_x = (unsigned char)ahead_x((int)v);
    my = put_y = (unsigned char)ahead_y((int)v);
  } else if (IS("shears")) {
    shttl = SHEARS_FRAMES;
    shx = LEFT + WIDE - 1;
    shy = TOP + TALL - 1;
  } else
    return 0;
  clear_way();
  return 1;
}

int spec_when(const char *words, double v) {
  static const signed char coil[7][2] = {{0, 0}, {-1, 0}, {-1, 1}, {0, 1},
                                         {1, 1}, {1, 0},  {1, -1}};
  static const signed char loop[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
  int i, x = sx[head_i], y = sy[head_i], n = (int)v;
  clear_way();
  if (IS("eat"))
    while (n--) {
      put_apple(ahead_x(1), ahead_y(1));
      one_step();
      clear_way();
    }
  else if (IS("step"))
    while (n--) one_step();
  else if (IS("wander"))
    for (i = 0; i < n; ++i) {
      /* round a block of four by four: longer than the snake */
      if (i % 4 == 3) turn((dir + 1) % 4 + 1);
      one_step();
    }
  else if (IS("turn"))
    turn(n);
  else if (IS("catch mouse")) {
    mttl = mouse_frames;
    hop = 0;
    mx = (unsigned char)ahead_x(1);
    my = (unsigned char)ahead_y(1);
    one_step();
  } else if (IS("catch shears")) {
    shttl = SHEARS_FRAMES;
    shx = (unsigned char)ahead_x(1);
    shy = (unsigned char)ahead_y(1);
    one_step();
  } else if (IS("hit wall")) {
    lift_snake();
    for (i = 0; i < START_LEN; ++i)
      lay_cell(START_LEN, i, LEFT + WIDE - 1 - i, TOP);
    one_step();
  } else if (IS("hit obstacle")) {
    rx[0] = (unsigned char)ahead_x(1);
    ry[0] = (unsigned char)ahead_y(1);
    bb_set_tile(rx[0], ry[0], TILE_ROCK);
    one_step();
  } else if (IS("hit body")) {
    lift_snake();
    for (i = 6; i >= 0; --i) lay_cell(7, i, x + coil[i][0], y + coil[i][1]);
    one_step();
  } else if (IS("step onto the tail")) {
    lift_snake();
    for (i = 3; i >= 0; --i) lay_cell(4, i, x + loop[i][0], y + loop[i][1]);
    one_step();
  } else if (IS("press start"))
    tap(1, BB_FIRE);
  else
    return 0;
  return 1;
}

static int rocks_on_snake(void) {
  int i, k, n = 0;
  for (i = 0; i < rocks; ++i)
    for (k = 0; k < slen; ++k) {
      unsigned char at = (unsigned char)(tail_i + k);
      n += sx[at] == rx[i] && sy[at] == ry[i];
    }
  return n;
}

/* The map is the seventeen by seventeen cells round the middle, its own middle being the ninth of both. */
const char *spec_place(int row, int column) {
  return rock_at((unsigned char)(MID_X + column - 9),
                 (unsigned char)(MID_Y + row - 9))
           ? "obstacle"
           : "nothing";
}

int spec_fact(const char *words, double *v) {
  if (IS("lives"))
    *v = lives;
  else if (IS("level"))
    *v = level;
  else if (IS("score"))
    *v = score * 10;
  else if (IS("length"))
    *v = slen;
  else if (IS("direction"))
    *v = dir + 1;
  else if (IS("multiple"))
    *v = streak();
  else if (IS("time"))
    *v = (bb_frames - clock0) / 50.0;
  else if (IS("playing"))
    *v = state == PLAY;
  else if (IS("game over"))
    *v = state == OVER;
  else if (IS("obstacles"))
    *v = rocks;
  else if (IS("obstacles solid"))
    *v = !settle;
  else if (IS("obstacles on the snake"))
    *v = rocks_on_snake();
  else if (IS("obstacles just ahead"))
    *v = rock_at(ahead_x(1), ahead_y(1)) + rock_at(ahead_x(2), ahead_y(2)) +
         rock_at(ahead_x(3), ahead_y(3));
  else if (IS("mouse"))
    *v = mttl > 0;
  else if (IS("mouse hops"))
    *v = dist(mx, my, put_x, put_y);
  else if (IS("meals of a snake that does not look"))
    *v = straight_for_meals();
  else if (IS("food share away"))
    *v = dist(fx, fy, sx[head_i], sy[head_i]) / (double)(WIDE + TALL);
  else if (IS("mouse share away"))
    *v = dist(mx, my, sx[head_i], sy[head_i]) / (double)(WIDE + TALL);
  else if (IS("shears"))
    *v = shttl > 0;
  else
    return 0;
  return 1;
}
