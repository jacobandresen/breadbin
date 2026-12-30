/* Coast's rules (blip-spec's coast.spec) played on the game. */
#include <math.h>
#include <stdio.h>
#include "spec.h"
#include "game.h"

static int ref_x, ref_speed, keep_target;
static unsigned int ref_clock;
static int aside; /* how far beside the car's middle a thing on the road lies */

void spec_start(void) {
  int n;
  tap(1, BB_FIRE);
  for (n = 0; state != STATE_DRIVE && n < 200; ++n) frames(1);
  if (state != STATE_DRIVE) broken("trip does not start");
  clock_f = stage_time;
  qm_frames = 0;
  free_road = 1;
  bend_override_on = 0;
  ref_x = car_x;
  ref_speed = speed;
  ref_clock = clock_f;
  keep_target = 0;
}

static void hold_secs(int bits, double secs) {
  int n = (int)lround(secs * 50.0);
  hold(1, bits);
  frames(n);
  hold(1, 0);
}

static void keep_speed_secs(double secs) {
  int n = (int)lround(secs * 50.0);
  while (n-- > 0) {
    if (speed < keep_target)
      hold(1, BB_UP);
    else if (speed > keep_target + 32)
      hold(1, BB_DOWN);
    else
      hold(1, 0);
    frames(1);
  }
  hold(1, 0);
}

static void gas_in_lane(double secs) {
  int n = (int)lround(secs * 50.0);
  while (n-- > 0) {
    int bits = BB_UP;
    if (car_x > 24)
      bits |= BB_LEFT;
    else if (car_x < -24)
      bits |= BB_RIGHT;
    hold(1, bits);
    frames(1);
  }
  hold(1, 0);
}

static void drive_clean_trip(int right_turns) {
  int forks_taken = 0, n, i, desired_x, bits, z1, z2, z3, cur_lane;
  int b_bend = 0, b_traf = 0, off_f = 0;
  char msg[160];
  free_road = 0;
  bend_override_on = 0;
  cur_lane = 0;
  for (n = 0; n < 20000 && !arrived_flag && state == STATE_DRIVE; ++n) {
    if (car_x > ROAD_HALF || car_x < -ROAD_HALF) ++off_f;
    /* Measure clearance in lane 1 (oncoming), lane 2 (0), and lane 3 (+1024) */
    z1 = 700;
    z2 = 700;
    z3 = 700;
    for (i = 0; i < MAX_TRAF; ++i) {
      if (t_on[i] == TK_NONE || t_z[i] < -18) continue;
      if (t_on[i] == TK_ONCOMING && t_z[i] < z1) z1 = t_z[i];
      if (t_on[i] != TK_ONCOMING) {
        if (t_x[i] >= -520 && t_x[i] <= 520 && t_z[i] < z2) z2 = t_z[i];
        if (t_x[i] >= 504 && t_x[i] <= 1544 && t_z[i] < z3) z3 = t_z[i];
      }
    }

    /* Pick target lane: fork choice in last 100 m, else clearest lane */
    if (stage_left != 0 && stage_m >= stage_len - 100) {
      desired_x = (forks_taken < right_turns) ? 450 : -450;
    } else {
      if (cur_lane == -760) {
        /* Return to lane 2 as soon as we pass the car there (or if oncoming approaches and lane 2 has room) */
        if (z2 >= 180 || (z1 < 280 && z2 >= 40)) cur_lane = 0;
      } else {
        if (cur_bend >= 5 && z3 >= 200)
          cur_lane = LANE_UNIT;
        else if (cur_bend <= -5 && z2 >= 200)
          cur_lane = 0;
        else if (z2 < 200 && z3 < 200 && z1 == 700 && cur_bend <= 2)
          cur_lane = -760;
        else if (cur_lane == 0 && z2 < 420 && z3 > z2)
          cur_lane = LANE_UNIT;
        else if (cur_lane == LANE_UNIT && z3 < 420 && z2 > z3)
          cur_lane = 0;
      }
      desired_x = cur_lane;
      /* Hug the inside of sharp bends when clear */
      if (cur_bend >= 5 && z3 >= 240)
        desired_x = 1100;
      else if (cur_bend <= -5 && z2 >= 240)
        desired_x = -400;
    }

    bits = BB_UP;
    /* Use nitrous for a clean launch up to top speed */
    if (nitros > 0 && nitro_t == 0 && speed < (200 << 4) && cur_bend == 0 &&
        z2 >= 400 && z3 >= 400) {
      bits |= BB_FIRE;
    }
    /* Brake for sharp bends, to cap launch nitrous at top speed, or for traffic */
    if ((cur_bend >= 5 || cur_bend <= -5) && speed > (225 << 4)) {
      bits = BB_DOWN;
      ++b_bend;
    } else if (nitro_t > 0 && speed >= TOP_SPEED) {
      bits = BB_DOWN;
    } else {
      int lim = (z2 < 180 && z3 < 180 && cur_lane != -760) ? 150 : 90;
      for (i = 0; i < MAX_TRAF; ++i) {
        int dx;
        if (t_on[i] == TK_NONE || t_on[i] == TK_ONCOMING) continue;
        if (t_z[i] > 0 && t_z[i] < lim && speed > t_spd[i]) {
          dx = car_x > t_x[i] ? car_x - t_x[i] : t_x[i] - car_x;
          if (dx < CAR_HALF_W + 20) {
            bits = BB_DOWN;
            ++b_traf;
            break;
          }
        }
      }
    }
    if (car_x < desired_x - 24)
      bits |= BB_RIGHT;
    else if (car_x > desired_x + 24)
      bits |= BB_LEFT;

    {
      unsigned char prev_st = stage;
      hold(1, bits);
      frames(1);
      if (stage != prev_st) {
        ++forks_taken;
        cur_lane = 0;
      }
    }
  }
  hold(1, 0);
  if (!arrived_flag) {
    snprintf(msg, sizeof msg,
             "did not arrive: stg=%d m=%u/%u dmg=%d bb=%d bt=%d off=%d",
             stage + 1, stage_m, stage_len, damage, b_bend, b_traf, off_f);
    broken(msg);
  }
}

/* Kilometres driven, on average, by somebody who holds the gas down and never brakes, or steers for the middle lane as
 * well. */
static double no_brake(int steers) {
  double sum = 0;
  int i, n;
  for (i = 0; i < 20; ++i) {
    start_trip(STATE_DRIVE);
    for (n = 0; n < 20000 && state == STATE_DRIVE; ++n) {
      hold(1, BB_UP | (!steers       ? 0
                       : car_x > 24  ? BB_LEFT
                       : car_x < -24 ? BB_RIGHT
                                     : 0));
      frames(1);
    }
    sum += dist_m / 1000.0;
  }
  hold(1, 0);
  return sum / 20;
}

/* How many cars drive through one another on the way, in ten trips of three minutes. */
static double through_each_other(void) {
  static unsigned char in[MAX_TRAF][MAX_TRAF];
  int i, j, n, t, met = 0;
  for (t = 0; t < 10; ++t) {
    start_trip(STATE_DRIVE);
    memset(in, 0, sizeof in);
    for (n = 0; n < 9000 && state == STATE_DRIVE; ++n) {
      speed = 230 * 16;
      car_x = LANE_UNIT;
      invuln_t = 100;
      clock_f = 3000 + (clock_f & 63);
      frames(1);
      for (i = 0; i < MAX_TRAF; ++i)
        for (j = 0; j < i; ++j) {
          int on = t_on[i] != TK_NONE && t_on[j] != TK_NONE &&
                   abs(t_z[i] - t_z[j]) < 14 && abs(t_x[i] - t_x[j]) < 420;
          if (on && !in[i][j]) ++met;
          in[i][j] = (unsigned char)on;
        }
    }
  }
  return met;
}

int spec_given(const char *words, double v) {
  if (IS("at the lights")) {
    state = STATE_LIGHTS;
    lights_t = LIGHTS_FRAMES;
    clock_f = stage_time;
    speed = 0;
    qm_frames = 0;
  } else if (IS("speed")) {
    speed = (short)lround(v * 16.0);
    ref_speed = speed;
    keep_target = speed;
  } else if (IS("bend to the right")) {
    bend_override_on = 1;
    bend_override = (signed char)lround(v);
  } else if (IS("aside")) {
    aside = (int)lround(v * LANE_UNIT);
  } else if (IS("on the shoulder")) {
    car_x = ROAD_HALF + 200;
    ref_x = car_x;
  } else if (IS("on the grass")) {
    car_x = SHOULDER_HALF + 150;
    ref_x = car_x;
  } else if (IS("damage")) {
    damage = (short)lround(v * 1000.0);
    damage_side = 1;
  } else if (IS("bottles")) {
    nitros = (unsigned char)lround(v);
  } else if (IS("car ahead at")) {
    clear_traffic();
    spawn_traffic_car(TK_SAME, 80, car_x, (short)lround(v * 16.0));
  } else if (IS("oncoming car ahead")) {
    clear_traffic();
    car_x = -LANE_UNIT;
    ref_x = car_x;
    spawn_traffic_car(TK_ONCOMING, 600, -LANE_UNIT, 130 << 4);
  } else if (IS("lane")) {
    car_x = ((int)lround(v) - 2) * LANE_UNIT;
  } else if (IS("another car far ahead")) {
    clear_traffic();
    spawn_traffic_car(TK_SAME, 400, 0, 120 << 4);
  } else if (IS("close passes in a row")) {
    close_streak = (unsigned char)lround(v);
  } else if (IS("stage")) {
    setup_stage((unsigned char)lround(v) - 1);
    clock_f = stage_time;
    ref_clock = clock_f;
  } else if (IS("clock")) {
    clock_f = (unsigned short)lround(v * 50.0);
    ref_clock = clock_f;
  } else {
    return 0;
  }
  return 1;
}

int spec_when(const char *words, double v) {
  int n;
  if (IS("gas")) {
    hold_secs(BB_UP, v);
  } else if (IS("brake")) {
    hold_secs(BB_DOWN, v);
  } else if (IS("brake with the gas down")) {
    hold_secs(BB_DOWN | BB_UP, v);
  } else if (IS("let it roll")) {
    hold_secs(0, v);
  } else if (IS("right")) {
    ref_x = car_x;
    hold_secs(BB_RIGHT, v);
  } else if (IS("keep the speed")) {
    ref_x = car_x;
    keep_speed_secs(v);
  } else if (IS("right with gas")) {
    ref_x = car_x;
    ref_speed = speed;
    hold_secs(BB_RIGHT | BB_UP, v);
  } else if (IS("hit a tree")) {
    car_x = GRASS_X - 100;
    side_x = GRASS_X;
    side_z = 24;
    hold(1, BB_UP);
    for (n = 0; n < 30 && spin_t == 0 && state != STATE_WRECK; ++n) frames(1);
    hold(1, 0);
    if (spin_t == 0 && state != STATE_WRECK) broken("did not hit tree");
  } else if (IS("scrape the rail")) {
    car_x = -(RAIL_X - 40);
    hold(1, BB_LEFT | BB_UP);
    for (n = 0; n < 30 && rail_cd == 0; ++n) frames(1);
    hold(1, 0);
    if (rail_cd == 0) broken("did not scrape rail");
  } else if (IS("gas in its lane")) {
    gas_in_lane(v);
  } else if (IS("nitrous")) {
    tap(1, BB_FIRE);
  } else if (IS("drive over bottle") || IS("drive over postcard")) {
    clear_traffic();
    if (speed < (100 << 4)) speed = 150 << 4;
    spawn_pickup(IS("drive over bottle") ? PK_BOTTLE : PK_POSTCARD, 30,
                 car_x + aside);
    hold(1, BB_UP);
    for (n = 0; n < 60 && pk_on[0] != PK_NONE; ++n) frames(1);
    hold(1, 0);
  } else if (IS("drive into it")) {
    unsigned char k0 = knocks;
    hold(1, BB_UP);
    for (n = 0; n < 250 && knocks == k0 && spin_t == 0 && state != STATE_WRECK;
         ++n)
      frames(1);
    hold(1, 0);
    if (knocks == k0 && spin_t == 0 && state != STATE_WRECK)
      broken("did not hit car");
  } else if (IS("another car is in the way")) {
    clear_traffic();
    speed = TOP_SPEED;
    spawn_traffic_car(TK_SAME, 4, car_x, 116 << 4);
    hold(1, BB_UP);
    frames(2);
    hold(1, 0);
  } else if (IS("it wants to change lanes")) {
    t_think[0] = 1;
    free_road = 0;
    frames(1);
    free_road = 1;
  } else if (IS("stay beside it")) {
    int total = (int)lround(v * 50.0);
    car_x = LANE_UNIT;
    speed = t_spd[0];
    t_z[0] = 0;
    for (n = 0; n < total; ++n) {
      if (speed < t_spd[0])
        hold(1, BB_UP);
      else if (speed > t_spd[0])
        hold(1, BB_DOWN);
      else
        hold(1, 0);
      frames(1);
    }
    hold(1, 0);
  } else if (IS("pass with room")) {
    int target_x;
    clear_traffic();
    target_x = car_x + CAR_HALF_W + (int)lround(v * LANE_UNIT);
    spawn_traffic_car(TK_SAME, 40, target_x, 80 << 4);
    for (n = 0; n < 120 && !(t_flags[0] & TF_PASSED); ++n) {
      if (speed < keep_target)
        hold(1, BB_UP);
      else
        hold(1, 0);
      frames(1);
    }
    hold(1, 0);
    if (!(t_flags[0] & TF_PASSED)) broken("did not pass car");
  } else if (IS("drive the quarter mile") ||
             IS("drive the quarter mile with nitrous")) {
    dist_m = 0;
    dist_rem = 0;
    qm_done = 0;
    qm_frames = 0;
    if (IS("drive the quarter mile with nitrous")) tap(1, BB_FIRE);
    hold(1, BB_UP);
    for (n = 0; n < 600 && !qm_done; ++n) frames(1);
    hold(1, 0);
    if (!qm_done) broken("did not finish quarter mile");
  } else if (IS("take the left fork") || IS("take the right fork")) {
    unsigned char prev_st = stage;
    ref_clock = clock_f;
    stage_m = stage_len - 20;
    car_x = IS("take the left fork") ? -LANE_UNIT : LANE_UNIT;
    speed = TOP_SPEED;
    hold(1, BB_UP);
    for (n = 0; n < 60 && stage == prev_st; ++n) frames(1);
    hold(1, 0);
    if (stage == prev_st) broken("did not cross fork");
  } else if (IS("drive at the sign")) {
    stage_m = stage_len - 10;
    car_x = 0;
    hold(1, BB_UP);
    for (n = 0; n < 60 && spin_t == 0; ++n) frames(1);
    hold(1, 0);
    if (spin_t == 0) broken("did not hit fork sign");
  } else if (IS("reach the goal")) {
    stage_m = stage_len - 15;
    speed = TOP_SPEED;
    hold(1, BB_UP);
    for (n = 0; n < 60 && !arrived_flag; ++n) frames(1);
    hold(1, 0);
    if (!arrived_flag) broken("did not reach goal");
  } else if (IS("drive the trip with right turns")) {
    drive_clean_trip((int)lround(v));
  } else {
    return 0;
  }
  return 1;
}

const char *spec_place(int row, int column) {
  unsigned char tile;
  if (row < 1 || row > 7 || column < 1 || column > STRETCHES) return "nothing";
  tile = chart[row * 40 + column - 1];
  return tile == ' '   ? "nothing"
         : tile == '-' ? "level"
         : tile == '/' ? "uphill"
                       : "downhill";
}

int spec_fact(const char *words, double *v) {
  if (IS("stage"))
    *v = stage + 1;
  else if (IS("clock"))
    *v = clock_f / 50.0;
  else if (IS("bottles"))
    *v = nitros;
  else if (IS("damage"))
    *v = damage / 1000.0;
  else if (IS("score"))
    *v = (double)score;
  else if (IS("speed"))
    *v = speed / 16.0;
  else if (IS("went across"))
    *v = fabs((double)(car_x - ref_x)) / LANE_UNIT;
  else if (IS("pushed left"))
    *v = (double)(ref_x - car_x) / LANE_UNIT;
  else if (IS("tyres squeal"))
    *v = tyres_squeal != 0;
  else if (IS("runs wide"))
    *v = car_x < ref_x;
  else if (IS("loses speed"))
    *v = speed < ref_speed;
  else if (IS("spins"))
    *v = spin_t > 0;
  else if (IS("on the road"))
    *v = (car_x >= -ROAD_HALF && car_x <= ROAD_HALF);
  else if (IS("trip is over"))
    *v = (state == STATE_TIMEUP || state == STATE_ARRIVED ||
          state == STATE_WRECK || state == STATE_RESULTS);
  else if (IS("extra points"))
    *v = (double)extra_score;
  else if (IS("has control"))
    *v = (no_ctrl_t == 0 && spin_t == 0);
  else if (IS("knocks"))
    *v = knocks;
  else if (IS("lane"))
    *v = car_x < -128 ? 1 : car_x > 128 ? 3 : 2;
  else if (IS("it warns"))
    *v = (t_flags[0] & TF_WARN) != 0;
  else if (IS("it edges over"))
    *v = (t_flags[0] & TF_EDGE) != 0;
  else if (IS("its speed"))
    *v = t_spd[0] / 16.0;
  else if (IS("it signals"))
    *v = (t_flags[0] & TF_SIGNAL) != 0;
  else if (IS("it moves over"))
    *v = (t_flags[0] & TF_MOVING) != 0;
  else if (IS("it keeps to its lane for"))
    *v = t_think[0] / 50.0;
  else if (IS("its lane"))
    *v = t_x[0] < -128 ? 1 : t_x[0] > 128 ? 3 : 2;
  else if (IS("points for a metre"))
    *v = dist_m ? (double)score / (double)dist_m : 0.0;
  else if (IS("close passes in a row"))
    *v = close_streak;
  else if (IS("quarter mile took"))
    *v = qm_frames / 50.0;
  else if (IS("clock gained"))
    *v = (double)((int)clock_f - (int)ref_clock) / 50.0;
  else if (IS("results are up"))
    *v = (state == STATE_RESULTS);
  else if (IS("arrived"))
    *v = arrived_flag != 0;
  else if (IS("stages driven"))
    *v = stages_driven;
  else if (IS("the queen of the road passed"))
    *v = queen_passed != 0;
  else if (IS("kilometres with only the gas down"))
    *v = no_brake(0);
  else if (IS("cars that drive through one another"))
    *v = through_each_other();
  else if (IS("kilometres down the middle without the brake"))
    *v = no_brake(1);
  else if (IS("kilometres"))
    *v = stage_len / 1000.0;
  else if (IS("seconds for the clock"))
    *v = stage_time / 50.0;
  else if (IS("cars in a kilometre"))
    *v = stage_cars / 10.0;
  else if (IS("slowest car"))
    *v = stage_slow;
  else if (IS("fastest car"))
    *v = stage_fast;
  else if (IS("postcards"))
    *v = stage_postcards;
  else if (IS("left leads to"))
    *v = stage_left;
  else if (IS("right leads to"))
    *v = stage_right;
  else if (IS("water on the left"))
    *v = (stage_water & WATER_LEFT) != 0;
  else if (IS("water on the right"))
    *v = (stage_water & WATER_RIGHT) != 0;
  else
    return 0;
  return 1;
}
