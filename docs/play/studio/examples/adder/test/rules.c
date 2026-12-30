/* Adder's rules (blip-spec's adder.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define WIDE  (PIT_R - PIT_L - 1.0)
#define HIGH  (PIT_B - PIT_T - 1.0)
#define MID_X 160 /* where the meetings are staged */
#define MID_Y 104
#define RUN   7 /* how far from a wall, a body or a gap its runner starts */

static int rival = 1, start_x, start_y;
static int aside; /* how far to the side of its way an egg lies */

const Tuned spec_tuned[] = {TUNED("turns a second", turn_speed, 65536 / 50.0),
                            TUNED("seconds between gaps", gap_frames, 50),
                            TUNED("seconds to an egg", egg_frames, 50),
                            {0}};

void spec_start(void) {
  tap(1, BB_FIRE);
}

/* An empty pit, with every viper but `a` and `b` along its top and bottom, out of the middle. */
static void clear(int a, int b) {
  int i;
  draw_pit();
  for (i = 0; i < vipers; ++i)
    if (alive[i] && i != a && i != b)
      put_viper((unsigned char)i, 250 - 90 * (i % 3), i < 3 ? 28 : 182,
                i < 3 ? 128 : 0);
}

static void put_at(int who, double x, double y, double deg) {
  start_x = (int)x;
  start_y = (int)y;
  put_viper((unsigned char)who, (short)x, (short)y,
            (unsigned char)(int)lround((deg - 90) / 360 * 256));
}

/* A body of `who`'s right across the way of what comes from the left, with a gap in it or none; its head is at the
 * top, going on up. */
static void bar(int who, int gap) {
  int y;
  put_viper((unsigned char)who, MID_X, MID_Y - 60, 192);
  for (y = MID_Y - 59; y < MID_Y + 60; ++y)
    if (!gap || y < MID_Y - 6 || y > MID_Y + 6)
      body((unsigned char)who, MID_X, (short)y);
  if (!gap) return;
  from_x[who] = MID_X;
  from_y[who] = MID_Y + 6;
  end_gap((unsigned char)who, MID_X, MID_Y - 6);
}

static void run(int who) {
  int n;
  for (n = 0; n < 18 && alive[who]; ++n) frames(1);
}

static void hit_wall(int who) {
  clear(who, who);
  put_at(who, PIT_R - RUN, MID_Y, 90);
  run(who);
}

static void hit_own(int who) {
  int y;
  clear(who, who);
  put_at(who, MID_X - RUN, MID_Y, 90);
  for (y = MID_Y - 20; y < MID_Y + 20; ++y)
    body((unsigned char)who, MID_X, (short)y);
  run(who);
}

static void hit_body(int who, int other, int gap) {
  clear(who, other);
  bar(other, gap);
  put_at(who, MID_X - RUN, MID_Y, 90);
  run(who);
}

static int first_rival(void) {
  int i;
  for (i = 0; i < vipers; ++i)
    if (alive[i] && !person[i]) return i;
  broken("no rival is in");
  return 0;
}

static void steer(int p, int bits, double secs) {
  hold(p, bits);
  frames((int)lround(secs * 50));
  hold(p, 0);
}

/* Rounds like this one with a rival's hands on your stick: how many seconds one lasts, or how many in a hundred are won. */
static double as_a_rival(int wins) {
  int i, n, at = round_no, played = 0, won = 0;
  for (i = 0; i < 30; ++i) {
    spec_given("round", at);
    lives[0] = 3;
    for (wait = n = 0; !wait && n < 5000; ++n) {
      if (n % vipers == 0) think(0);
      hold(1, turning[0] < 0 ? BB_LEFT : turning[0] ? BB_RIGHT : 0);
      frames(1);
    }
    played += n;
    won += alive[0];
  }
  hold(1, 0);
  return wins ? 100.0 * won / 30 : played / 50.0 / 30;
}

static int heading(int i) {
  return ((int)lround(way[i] / 65536.0 * 360) + 90) % 360;
}

int spec_given(const char *words, double v) {
  if (IS("round")) {
    round_no = (unsigned char)v;
    vipers = (unsigned char)(v > 5 ? 6 : v + 1);
    start_round();
  } else if (IS("lives"))
    lives[0] = (unsigned char)v;
  else if (IS("aside"))
    aside = (int)lround(v * WIDE);
  else if (IS("you across")) {
    clear(0, 0);
    put_at(0, PIT_L + 1 + WIDE * v, MID_Y, 0);
  } else if (IS("you heading")) {
    int x = start_x ? start_x : MID_X;
    clear(0, 0);
    put_at(0, x, MID_Y, v);
  } else if (IS("second heading")) {
    clear(1, 1);
    put_at(1, MID_X, MID_Y, v);
  } else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int n;
  if (strstr(words, "rival") && !IS("rival turns")) rival = first_rival();
  if (IS("press"))
    tap(1, BB_FIRE);
  else if (IS("second press"))
    tap(2, BB_FIRE);
  else if (IS("steer left"))
    steer(1, BB_LEFT, v);
  else if (IS("steer right"))
    steer(1, BB_RIGHT, v);
  else if (IS("second steers right"))
    steer(2, BB_RIGHT, v);
  else if (IS("go through gap"))
    hit_body(0, rival, 1);
  else if (IS("go through gap again")) {
    vx[0] = (MID_X - 1) << 7;
    vy[0] = (MID_Y + 4) << 7;
    run(0);
  } else if (IS("rival goes through gap"))
    hit_body(rival, 0, 1);
  else if (IS("eat egg")) {
    clear(0, 0);
    put_at(0, MID_X - RUN - 8, MID_Y, 90);
    egg = 1;
    egg_x = MID_X;
    egg_y = MID_Y + aside;
    run(0);
  } else if (IS("hit wall"))
    hit_wall(0);
  else if (IS("hit own body"))
    hit_own(0);
  else if (IS("hit rival body"))
    hit_body(0, rival, 0);
  else if (IS("rival hits wall"))
    hit_wall(rival);
  else if (IS("rival hits own body"))
    hit_own(rival);
  else if (IS("rival hits your body"))
    hit_body(rival, 0, 0);
  else if (IS("meet head on")) {
    clear(0, rival);
    put_at(0, MID_X - RUN, MID_Y, 90);
    put_at(rival, MID_X + 2, MID_Y, 270);
    run(0);
  } else if (IS("rival faces wall")) {
    clear(rival, rival);
    put_at(rival, MID_X + WIDE * 0.15, MID_Y, 90);
  } else if (IS("rival sees egg")) {
    clear(rival, rival);
    put_at(rival, MID_X, MID_Y, 90);
    egg = 1;
    egg_x = MID_X + (int)(WIDE * 0.17);
    egg_y = MID_Y + (int)(WIDE * 0.17);
  } else if (IS("rival turns")) {
    for (n = 0; !turning[rival]; ++n) {
      if (n == 250) broken("the rival never turns");
      frames(1);
    }
  } else
    return 0;
  return 1;
}

/* The nearest two heads, or a head and the wall, are to each other. */
static double nearest(int walls) {
  double best = 999, x, y;
  int i, j;
  for (i = 0; i < vipers; ++i) {
    x = vx[i] / 128.0;
    y = vy[i] / 128.0;
    if (walls)
      best = fmin(best, fmin(fmin(x - PIT_L - 1, PIT_R - x),
                             fmin(y - PIT_T - 1, PIT_B - y)));
    else
      for (j = i + 1; j < vipers; ++j)
        best = fmin(best, hypot(x - vx[j] / 128.0, y - vy[j] / 128.0));
  }
  return best / WIDE;
}

int spec_fact(const char *words, double *v) {
  int i, n = 0, people = person[0] + person[1];
  for (i = 0; i < vipers; ++i) n += alive[i] && !person[i];
  if (IS("lives"))
    *v = lives[0];
  else if (IS("second lives"))
    *v = person[1] ? lives[1] : 0;
  else if (IS("score"))
    *v = score[0];
  else if (IS("second score"))
    *v = score[1];
  else if (IS("rival score"))
    *v = score[rival];
  else if (IS("round"))
    *v = round_no;
  else if (IS("people"))
    *v = people;
  else if (IS("vipers"))
    *v = vipers - !lives[0] - (person[1] && !lives[1]);
  else if (IS("you in"))
    *v = alive[0];
  else if (IS("second in"))
    *v = alive[1];
  else if (IS("rival in"))
    *v = alive[rival];
  else if (IS("rivals in"))
    *v = n;
  else if (IS("you across"))
    *v = (vx[0] / 128.0 - PIT_L - 1) / WIDE;
  else if (IS("you heading"))
    *v = heading(0);
  else if (IS("second heading"))
    *v = heading(1);
  else if (IS("rival turned to the egg"))
    *v = heading(rival) > 105;
  else if (IS("body at start"))
    *v = bb_pget((short)start_x, (short)start_y);
  else if (IS("rival body stays"))
    *v = bb_pget((short)start_x, (short)start_y);
  else if (IS("gaps in you")) {
    for (i = 0, *v = 0; i < gaps; ++i) *v += gap_of[i] == 0;
  } else if (IS("gaps"))
    *v = gaps;
  else if (IS("gap length"))
    *v = hypot(gap_dx[0], gap_dy[0]) / WIDE;
  else if (IS("egg"))
    *v = egg;
  else if (IS("egg from you"))
    *v = egg ? hypot(egg_x - vx[0] / 128.0, egg_y - vy[0] / 128.0) / WIDE : 1;
  else if (IS("nearest head"))
    *v = nearest(0);
  else if (IS("nearest wall"))
    *v = nearest(1);
  else if (IS("rival from wall"))
    *v = (PIT_R - vx[rival] / 128.0) / WIDE;
  else if (IS("seconds a round lasts among rivals"))
    *v = as_a_rival(0);
  else if (IS("rounds won in a hundred among rivals"))
    *v = as_a_rival(1);
  else if (IS("round over"))
    *v = state == PLAY && wait > 0;
  else if (IS("game over"))
    *v = state == OVER;
  else
    return 0;
  return 1;
}
