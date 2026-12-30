/* Rally's rules (blip-spec's rally.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define MIDDLE (COURT_H / 2)

void spec_start(void) {
  tap(1, BB_FIRE);
}

/* The ball in play, its left edge at `x` and its middle at `y`. */
static void ball(double x, double y, int vx) {
  state = PLAY;
  bx = (short)(x * 32);
  by = (short)((y - BALL_SZ / 2) * 32);
  bvx = (short)vx;
  bvy = 0;
}

/* The left bat, held still or going `way`'s way, returns a flat ball `at` of its height below its middle. */
static void hit(double at, int way) {
  int n;
  ly = PAD_MID;
  ball(LPAD_X + PAD_W + 1, MIDDLE + PAD_H * at, -speeds[returns]);
  hold(1, way);
  for (n = 0; bvx < 0; ++n) {
    if (n > 30) broken("the bat does not return the ball");
    ly = PAD_MID; /* back where the ball is: only how it moves counts */
    frames(1);
  }
  hold(1, 0);
}

/* The computer returns a flat ball that comes to it from mid-court. */
static void computer_hits(void) {
  int n;
  ry = PAD_MID;
  ball(COURT_W / 2, MIDDLE, speeds[0]);
  choose_spot();
  for (n = 0; bvx > 0; ++n) {
    if (n > 100) broken("the computer does not return the ball");
    frames(1);
  }
}

/* How often, on average, a left bat that is always there sends the ball back until the computer misses. It takes the ball
 * anywhere up to nine tenths of the way out to its ends. */
static double returns_for_a_point(void) {
  int i, n, all = 0, off, came;
  for (i = 0; i < 100; ++i) {
    lscore = off = 0;
    for (n = 0; state != SERVE; ++n) {
      if (n > 500) broken("no serve after a point");
      frames(1);
    }
    tap(1, BB_FIRE);
    while (state == PLAY && all < 10000) {
      came = bvx < 0;
      ly = (short)(by + (BALL_SZ / 2 - PAD_H / 2) * 32 - off);
      frames(1);
      if (came && bvx > 0) {
        ++all;
        off = (int)bb_rnd_range(0, 9 * PAD_H / 10 * 32) - 9 * PAD_H / 20 * 32;
      }
    }
  }
  return all / 100.0;
}

static void miss(int left) {
  int n;
  ly = ry = PAD_TOP;
  ball(left ? LPAD_X : RPAD_X, COURT_H - 60, left ? -speeds[0] : speeds[0]);
  for (n = 0; state == PLAY; ++n) {
    if (n > 100) broken("the missed ball is no point");
    frames(1);
  }
}

static void move(int p, int way, double secs) {
  hold(p, way);
  frames((int)lround(secs * 50));
  hold(p, 0);
}

int spec_given(const char *words, double v) {
  if (IS("players"))
    two_player = v == 2;
  else if (IS("left score"))
    lscore = (unsigned char)v;
  else if (IS("right score"))
    rscore = (unsigned char)v;
  else if (IS("left bat"))
    ly = (short)((COURT_H * v - PAD_H / 2) * 32);
  else if (IS("right bat"))
    ry = (short)((COURT_H * v - PAD_H / 2) * 32);
  else if (IS("ball at"))
    ball(COURT_W / 2, COURT_H * v, 0);
  else if (IS("ball across"))
    bvx = (short)lround(v * COURT_W * 32 / 50);
  else if (IS("ball drift"))
    bvy = (short)lround(v * COURT_H * 32 / 50);
  else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int n = (int)v;
  if (IS("press"))
    tap(1, BB_FIRE);
  else if (IS("bat up"))
    move(1, BB_UP, v);
  else if (IS("bat down"))
    move(1, BB_DOWN, v);
  else if (IS("second bat up"))
    move(2, BB_UP, v);
  else if (IS("second bat down"))
    move(2, BB_DOWN, v);
  else if (IS("hit"))
    while (n--) hit(0, 0);
  else if (IS("hit at"))
    hit(v, 0);
  else if (IS("hit going up"))
    hit(0, BB_UP);
  else if (IS("hit going down"))
    hit(0, BB_DOWN);
  else if (IS("computer hits"))
    computer_hits();
  else if (IS("left misses"))
    miss(1);
  else if (IS("right misses"))
    miss(0);
  else
    return 0;
  return 1;
}

static double bat(int y) {
  return (y / 32.0 + PAD_H / 2) / COURT_H;
}

int spec_fact(const char *words, double *v) {
  if (IS("left score"))
    *v = lscore;
  else if (IS("right score"))
    *v = rscore;
  else if (IS("left bat"))
    *v = bat(ly);
  else if (IS("right bat"))
    *v = bat(ry);
  else if (IS("bat height"))
    *v = (double)PAD_H / COURT_H;
  else if (IS("serving"))
    *v = state == SERVE;
  else if (IS("match over"))
    *v = state == OVER;
  else if (IS("ball across"))
    *v = abs(bvx) * 50 / 32.0 / COURT_W;
  else if (IS("ball drift"))
    *v = bvy * 50 / 32.0 / COURT_H;
  else if (IS("ball steepness"))
    *v = abs(bvy) * 50 / 32.0 / COURT_H;
  else if (IS("ball goes"))
    *v = bvx > 0 ? 2 : 4;
  else if (IS("returns until the computer misses"))
    *v = returns_for_a_point();
  else if (IS("computer aims off"))
    *v = abs(ai_off) / 32.0 / PAD_H;
  else
    return 0;
  return 1;
}
