/* Bouncer's rules (blip-spec's bouncer.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define WIDE  (RIGHT_WALL - LEFT_WALL)
#define HIGH  (BOTTOM - TOP_WALL)
#define MIDST (3 * COLS + 5) /* a brick with others all round it */

static int fell;  /* prizes let fall */
static int aside; /* how far beside the bat's middle a prize falls */

void spec_start(void) {
  tap(1, BB_FIRE);
}

/* On to the next ball, if one was lost, and into play. */
static void into_play(void) {
  int n;
  for (n = 0; state != PLAY; ++n) {
    if (n > 200) broken("no ball comes into play");
    if (state == LAUNCH)
      tap(1, BB_FIRE);
    else
      frames(1);
  }
}

/* The ball's middle at x, y (pixels), its way `deg` degrees clockwise of up. */
static void ball(double x, double y, double deg) {
  into_play();
  ballx[0] = (short)((x - BALL / 2) * 64);
  bally[0] = (short)((y - BALL / 2) * 64);
  spin[0] = 0;
  curved[0] = 0;
  speed[0] = active_pace();
  turn(0, (unsigned short)(int)lround(deg / 360 * 65536));
}

/* The ball falls straight onto the bat at `rel` of half its width, the stick held at `stick`. */
static void land(double rel, int stick) {
  int n;
  ball(0, 0, 180);
  hold(1, stick);
  for (n = 0; n < 60; ++n) {
    double go = stick == BB_LEFT ? -1.6 : stick == BB_RIGHT ? 1.6 : 0;
    ball(batpos / 16.0 + batw / 2.0 * (1 + rel) + go, BAT_TOP - BALL / 2 - 0.5,
         180);
    frames(1);
    if (RISING(0)) {
      hold(1, 0);
      return;
    }
  }
  broken("the bat does not return the ball");
}

/* The ball, rising, hits brick i from below. */
static void strike(int i) {
  int n, k, was = brick[i], on;
  for (n = 0; n < 10; ++n) {
    on = 0;
    for (k = 0; k < PRIZES; ++k) on += prizeon[k] != 0;
    ball(i % COLS * 32 + 16, (WALL_CY + i / COLS + 1) * 8 + BALL / 2, 0);
    frames(1);
    for (k = 0; k < PRIZES; ++k) on -= prizeon[k] != 0;
    if (on < 0) fell -= on;
    if (brick[i] != was) return;
  }
  broken("the ball does not hit the brick");
}

static int last_brick(void) {
  int i = BRICKS - 1;
  while (i >= 0 && brick[i] == GONE) --i;
  if (i < 0) broken("no brick is left");
  return i;
}

static void catch(int kind) {
  into_play();
  ball(LEFT_WALL + WIDE / 2, TOP_WALL + HIGH * 0.6,
       0); /* out of the way while the prize falls */
  prizeon[0] = (unsigned char)kind;
  prizex[0] = (short)(batx + batw / 2 - 11 + aside);
  prizey[0] = (BAT_TOP - 10) * 16;
  frames(2);
}

static void move(int stick, double secs) {
  hold(1, stick);
  frames((int)lround(secs * 50));
  hold(1, 0);
}

static void lose(void) {
  int n, i, balls = 0, on;
  into_play();
  for (i = 0; i < BALLS; ++i) balls += ballon[i];
  for (i = 0; !ballon[i]; ++i);
  ballx[i] = (LEFT_WALL + 20) << 6;
  bally[i] = (BOTTOM - 1) << 6;
  turn(i, 0x8000);
  for (n = 0; n < 10; ++n) {
    frames(1);
    for (on = i = 0; i < BALLS; ++i) on += ballon[i];
    if (state != PLAY || on != balls) return;
  }
  broken("the ball is not lost");
}

/* A long wait is about the clock, not the ball: keep it off the ground. */
void spec_wait(double secs) {
  int n = (int)lround(secs * 50);
  while (n--) {
    if (secs > 2 && state == PLAY) {
      ballx[0] = (LEFT_WALL + WIDE / 2) << 6;
      bally[0] = (TOP_WALL + HIGH * 6 / 10) << 6;
    }
    frames(1);
  }
}

int spec_given(const char *words, double v) {
  int i, n = (int)v;
  if (IS("level")) {
    level = (unsigned char)n;
    build_wall();
    serve();
  } else if (IS("score"))
    score = (unsigned int)(n / 10);
  else if (IS("lives"))
    lives = (unsigned char)n;
  else if (IS("full wall")) {
    memset(brick, PLAIN, BRICKS);
    bricks = BRICKS;
  } else if (IS("bricks")) {
    memset(brick, GONE, BRICKS);
    brick[4] = PLAIN;
    bricks = 1;
  } else if (IS("aside"))
    aside = (int)lround(v * WIDE);
  else if (IS("bombs side by side"))
    for (i = 0; i < n; ++i) brick[MIDST + i] = BOMB;
  else if (IS("ball at")) {
    into_play();
    ballx[0] = (short)((LEFT_WALL + WIDE * v - BALL / 2) * 64);
  } else if (IS("ball height")) {
    into_play();
    bally[0] = (short)((TOP_WALL + HIGH * v - BALL / 2) * 64);
  } else if (IS("ball angle")) {
    into_play();
    speed[0] = active_pace();
    turn(0, (unsigned short)(int)lround(v / 360 * 65536));
  } else if (IS("time without a brick"))
    since_break = (unsigned short)(v * 50);
  else if (IS("ball's time in play")) {
    into_play();
    in_play = (unsigned short)(v * 50);
  } else if (IS("prize height")) {
    into_play();
    prizeon[0] = SPR_PICKUP_W;
    prizex[0] = LEFT_WALL;
    prizey[0] = (short)((TOP_WALL + HIGH * v) * 16);
  } else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int i, n = (int)v;
  if (IS("press"))
    tap(1, BB_FIRE);
  else if (IS("bat left"))
    move(BB_LEFT, v);
  else if (IS("bat right"))
    move(BB_RIGHT, v);
  else if (IS("dash right") || IS("slow taps right")) {
    tap(1, BB_RIGHT);
    frames(IS("dash right") ? 9 : 14);
    move(BB_RIGHT, v);
  } else if (IS("fall past")) {
    into_play();
    ball(batpos / 16.0 + batw / 2.0 * (1 + v), BAT_TOP - BALL / 2 - 0.5, 180);
    frames(3);
  } else if (IS("land at"))
    land(v, 0);
  else if (IS("meet"))
    land(0, n == 2 ? BB_RIGHT : BB_LEFT);
  else if (IS("meet dashing")) {
    into_play();
    dash_t = DASH_FRAMES;
    dash_left = 0;
    land(0, 0);
  } else if (IS("ring bell")) {
    while (n--) {
      bell_t = 0;
      ball(bell_x + 5, TOP_WALL + BALL / 2 + 2, 0);
      frames(1);
    }
  } else if (IS("strike row")) {
    for (i = (n - 1) * COLS; i < n * COLS && brick[i] != PLAIN; ++i);
    if (i == n * COLS) broken("the row has no plain brick");
    strike(i);
  } else if (IS("break") || IS("break all"))
    while (n--) strike(last_brick());
  else if (IS("strike steel")) {
    brick[BRICKS - 1] = STEEL;
    strike(BRICKS - 1);
  } else if (IS("strike steel again"))
    strike(BRICKS - 1);
  else if (IS("strike bomb"))
    strike(MIDST);
  else if (IS("catch wide"))
    catch(SPR_PICKUP_W);
  else if (IS("catch narrow"))
    catch(SPR_PICKUP_N);
  else if (IS("catch slow"))
    catch(SPR_PICKUP_S);
  else if (IS("catch life"))
    catch(SPR_PICKUP_L);
  else if (IS("catch multi"))
    catch(SPR_PICKUP_M);
  else if (IS("catch fire"))
    catch(SPR_PICKUP_F);
  else if (IS("lose ball"))
    lose();
  else
    return 0;
  return 1;
}

/* How long a wall of this level stands, on average, against a bat that is always under the ball. It meets the ball
 * anywhere up to nine tenths of the way out to its ends. */
static double wall_stands(void) {
  int i, k, low, off = 0, at = level;
  long played = 0;
  for (i = 0; i < 30; ++i) {
    spec_given("level", at);
    for (state = LAUNCH; state != CLEAR && played < 30L * 50 * 600; ++played) {
      into_play();
      for (low = -1, k = 0; k < BALLS; ++k)
        if (ballon[k] && !RISING(k) && (low < 0 || bally[k] > bally[low]))
          low = k;
      if (low < 0)
        off = (int)bb_rnd_range(0, 180) - 90;
      else
        batpos =
          bb_clamp((ballx[low] >> 2) + BALL * 8 - batw * 8L * (100 + off) / 100,
                   LEFT_WALL << 4, (RIGHT_WALL - batw) << 4);
      frames(1);
    }
  }
  return played / 50.0 / 30;
}

static int count(int kind) {
  int i, n = 0;
  for (i = 0; i < BRICKS; ++i) n += brick[i] == kind;
  return n;
}

/* This level's wall built two thousand times: bricks of a kind in a hundred, or the most in one wall. */
static double walls(int kind, int most) {
  long all = 0, found = 0;
  int i, n, best = 0;
  for (i = 0; i < 2000; ++i) {
    build_wall();
    n = count(kind);
    all += bricks;
    found += n;
    if (n > best) best = n;
  }
  return most ? best : 100.0 * found / all;
}

const char *spec_place(int row, int column) {
  return row > 0 && row <= ROWS && column > 0 && column <= COLS &&
             brick[(row - 1) * COLS + column - 1]
           ? "brick"
           : "nothing";
}

int spec_fact(const char *words, double *v) {
  double deg = lean(0) / 65536.0 * 360;
  if (IS("lives"))
    *v = lives;
  else if (IS("level"))
    *v = level;
  else if (IS("score"))
    *v = score * 10.0;
  else if (IS("bricks"))
    *v = BRICKS - count(GONE);
  else if (IS("balls"))
    *v = ballon[0] + ballon[1] + ballon[2];
  else if (IS("bat at"))
    *v = (batpos / 16.0 + batw / 2.0 - LEFT_WALL) / WIDE;
  else if (IS("bat width"))
    *v = (double)batw / WIDE;
  else if (IS("ball across"))
    *v = (ballx[0] / 64.0 + BALL / 2 - LEFT_WALL) / WIDE;
  else if (IS("ball angle"))
    *v = deg;
  else if (IS("ball lean"))
    *v = fabs(deg);
  else if (IS("ball rising"))
    *v = RISING(0);
  else if (IS("ball speed"))
    *v = speed[0] / 480.0;
  else if (IS("pace"))
    *v = pace / 480.0;
  else if (IS("curving"))
    *v = spin[0] > 0 ? 2 : spin[0] < 0 ? 4 : 0;
  else if (IS("prize height"))
    *v = (prizey[0] / 16.0 - TOP_WALL) / HIGH;
  else if (IS("prizes let fall"))
    *v = fell;
  else if (IS("steel in a hundred"))
    *v = walls(STEEL, 0);
  else if (IS("most bombs"))
    *v = walls(BOMB, 1);
  else if (IS("seconds a wall stands"))
    *v = wall_stands();
  else if (IS("waiting"))
    *v = state == LAUNCH;
  else
    return 0;
  return 1;
}
