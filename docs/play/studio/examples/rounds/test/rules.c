/* Rounds' rules (blip-spec's rounds.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

static int street_map = 1, aside;

static void set_off(void) {
  state = ST_PLAY;
  haz_n = awake_n = 0;
  cycle_next[0] = 60000U;
  cycle_next[1] = 60000U;
}

void spec_start(void) {
  tap(1, BB_FIRE);
  street_map = 1;
  aside = 0;
  set_off();
}

static void pass_everyone(unsigned char done) {
  unsigned char s, r;
  judged = ROWS;
  for (s = 0; s < 2; ++s) {
    for (r = 0; r < ROWS; ++r) {
      if (!(house_st[s][r] & HF_SUB)) continue;
      house_st[s][r] &= (unsigned char)~HF_DONE;
      if (done) house_st[s][r] |= HF_DONE;
    }
  }
}

static int find_right_house(unsigned char sub, unsigned char want_done) {
  int r;
  for (r = 0; r < ROWS; ++r) {
    unsigned char st = house_st[SIDE_R][r];
    if (!is_house(street[SIDE_R][r])) continue;
    if (((st & HF_SUB) != 0) == (sub != 0) &&
        ((st & HF_DONE) != 0) == (want_done != 0)) {
      return r;
    }
  }
  broken("no matching house");
  return 0;
}

static void throw_at(int row, int on_q2) {
  Paper p;
  int i;
  bike_d = 0;
  throw_cd[0] = throw_cd[1] = 0;
  p.x = bike_x;
  p.d = 40;
  p.side = SIDE_R;
  calc_flight(&p);
  bike_d = (short)(door_d_q2((unsigned char)row) + on_q2 - p.fd);
  throw_paper(SIDE_R, two_player ? 1 : 0);
  for (i = 0; i < 60; ++i) update_papers();
}

static Hazard *put_hz(unsigned char kind, unsigned char side, int ahead_q2) {
  init_hazard(&hazards[0], kind, side, 5, (int)(bike_x >> 2));
  hazards[0].d = (short)(bike_d + ahead_q2);
  hazards[0].seg = turned;
  haz_n = 1;
  awake_n = 0;
  wake(&hazards[0]);
  third = 1; /* the first of awake[] moves in the next frame */
  return &hazards[0];
}

/* Somebody who is six pixels before the line they stop at. */
static short it_from;
static void at_the_lights(unsigned char kind, unsigned char side) {
  Hazard *h;
  bike_x = RIDE_R;
  h = put_hz(kind, side, 0);
  h->phase = PH_GO;
  if (kind == HZ_CAR) {
    h->flags |= HZF_ONCOMING;
    h->x = CAR_LANE_L;
  }
  hz_solid(h); /* (for hl) */
  it_from = h->d =
    side ? CROSS_D_Q2 + 64 - hl - 24 : CROSS_D_Q2 + LOT_Q2 - 64 + hl + 24;
}

static int ride_into(const char *what) {
  unsigned char kind;
  Hazard *h;
  if (!strcmp(what, "bridge railing")) {
    int r;
    for (r = 0; r < ROWS && street[0][r] != TILE_MAP_BRIDGE; ++r);
    if (r == ROWS) broken("no bridge");
    bike_d = door_d_q2((unsigned char)r);
    bike_x = RAIL_R;
    frames(1);
    return 1;
  }
  if (!strcmp(what, "statue")) {
    bike_d = (short)(STATUE_D_Q2 - STATUE_HALF_Q2);
    bike_x = MID_X;
    turned = 1;
    frames(1);
    return 1;
  }

  if (!strcmp(what, "car"))
    kind = HZ_CAR;
  else if (!strcmp(what, "bus") || !strcmp(what, "passengers"))
    kind = HZ_BUS;
  else if (!strcmp(what, "van"))
    kind = HZ_VAN;
  else if (!strcmp(what, "crossing car"))
    kind = HZ_CROSSCAR;
  else if (!strcmp(what, "dog"))
    kind = HZ_DOG;
  else if (!strcmp(what, "skater"))
    kind = HZ_BLADER;
  else if (!strcmp(what, "walker"))
    kind = HZ_WALKER;
  else if (!strcmp(what, "cyclist"))
    kind = HZ_CYCLIST;
  else if (!strcmp(what, "stall"))
    kind = HZ_STALL;
  else if (!strcmp(what, "cart"))
    kind = HZ_CART;
  else if (!strcmp(what, "sprinkler"))
    kind = HZ_SPRINKLER;
  else if (!strcmp(what, "puddle"))
    kind = HZ_PUDDLE;
  else if (!strcmp(what, "pigeons"))
    kind = HZ_PIGEONS;
  else
    return 0;

  if (!strcmp(what, "passengers")) bike_x = BIKE_LANE_R;
  h = put_hz(kind, SIDE_R, 0);
  h->phase = !strcmp(what, "passengers") ? PH_TELL : PH_GO;
  if (!strcmp(what, "sprinkler")) {
    h->t = SPRAY_OFF_F + SPRAY_HISS_F + 25;
  } else if (!strcmp(what, "car")) {
    h->x = bike_x + aside;
    h->flags |= HZF_ONCOMING;
  } else if (strcmp(what, "passengers")) {
    h->x = bike_x + aside;
  }
  frames(1);
  haz_n = 0;
  return 1;
}

static void move_stick(int bits, double secs) {
  hold(1, bits);
  frames((int)lround(secs * 50.0));
  hold(1, 0);
}

/* How many go through something that is as solid as they are, in a day ridden to its end by somebody nothing hurts. */
static double through_each_other(int riders) {
  static unsigned char met[MAX_HAZARDS][MAX_HAZARDS];
  int t, i, j, wide, len, n = 0;
  const Hazard *a, *b;
  memset(met, 0, sizeof met);
  begin_day();
  state = ST_PLAY;
  for (t = 0; t < 5000 && state == ST_PLAY; ++t) {
    safe_t = 100;
    frames(1);
    for (i = 0; i < haz_n; ++i) {
      a = &hazards[i];
      if (!hz_solid(a) || hz_is_rider(a->kind) != riders) continue;
      if (!riders && a->kind != HZ_CAR && a->kind != HZ_BUS &&
          a->kind != HZ_VAN && a->kind != HZ_CROSSCAR)
        continue;
      wide = hw - 12;
      len = hl - 12;
      for (j = 0; j < haz_n; ++j) {
        b = &hazards[j];
        if (!riders && j >= i) break;
        if (b->kind != HZ_CAR && b->kind != HZ_BUS && b->kind != HZ_VAN &&
            b->kind != HZ_CROSSCAR && !(riders && b->kind == HZ_DOG))
          continue;
        if (!hz_solid(b) || a->seg != b->seg || met[i][j] ||
            abs(a->x - b->x) >= wide + hw || abs(a->d - b->d) >= len + hl)
          continue;
        met[i][j] = 1;
        ++n;
      }
    }
  }
  return n;
}

int spec_given(const char *words, double v) {
  int i, s, r, keep;
  if (IS("day")) {
    day = (unsigned char)((int)v - 1);
    street_map = 0;
    begin_day();
    set_off();
  } else if (IS("week")) {
    week = (unsigned char)(int)v;
    begin_day();
    set_off();
  } else if (IS("lives")) {
    lives = (unsigned char)(int)v;
  } else if (IS("score")) {
    score = (unsigned long)lround(v);
  } else if (IS("papers")) {
    papers = (unsigned char)(int)v;
  } else if (IS("across")) {
    bike_x = (short)(CURB_L + (int)lround(v * (CURB_R - CURB_L)));
  } else if (IS("aside")) {
    aside = (int)lround(v * (CURB_R - CURB_L));
  } else if (IS("speed")) {
    speed = (short)lround(v * LOT_PX * 10.0);
  } else if (IS("letterboxes in a row")) {
    run_count = (unsigned char)(int)v;
  } else if (IS("hearts")) {
    unsigned char h = (unsigned char)(int)v;
    for (s = 0; s < 2; ++s)
      for (r = 0; r < ROWS; ++r)
        house_st[s][r] =
          (unsigned char)((house_st[s][r] & ~HF_HEARTS) | (h & HF_HEARTS));
  } else if (IS("subscribers")) {
    keep = (int)v;
    lost_one = 1;
    i = 0;
    for (s = 0; s < 2; ++s) {
      for (r = 0; r < ROWS; ++r) {
        if (house_st[s][r] & HF_SUB) {
          if (i >= keep) house_st[s][r] &= (unsigned char)~HF_SUB;
          ++i;
        }
      }
    }
  } else if (IS("seconds into the lights")) {
    ride_t = (unsigned short)lround(v * 50.0);
  } else if (IS("car ahead") || IS("dog ahead") || IS("bus ahead")) {
    bike_x = RIDE_R;
    put_hz(IS("car ahead")   ? HZ_CAR
           : IS("bus ahead") ? HZ_BUS
                             : HZ_DOG,
           SIDE_L, (short)lround(v * LOT_PX * 4.0));
  } else if (IS("cyclist ahead")) {
    put_hz(HZ_CYCLIST, SIDE_R, (short)lround(v * LOT_PX * 4.0))->phase = PH_GO;
  } else if (IS("cyclist coming")) {
    put_hz(HZ_CYCLIST, SIDE_L, (short)lround(v * LOT_PX * 4.0))->phase = PH_GO;
  } else if (IS("rider behind a van")) {
    bike_x = RIDE_R;
    put_hz(HZ_CYCLIST, SIDE_L, 3 * LOT_Q2)->phase = PH_GO;
    init_hazard(&hazards[1], HZ_VAN, SIDE_L, 5, 0);
    hazards[1].d = (short)(hazards[0].d - LOT_Q2 * 3 / 2);
    hazards[1].seg = turned;
    haz_n = 2;
    wake(&hazards[1]);
  } else if (IS("tourist ahead")) {
    put_hz(HZ_TOURIST, SIDE_R, (int)lround(v * LOT_Q2))->phase = PH_GO;
  } else if (IS("cyclist at the lights")) {
    at_the_lights(HZ_CYCLIST, SIDE_R);
  } else if (IS("car at the lights")) {
    at_the_lights(HZ_CAR, SIDE_L);
  } else if (IS("before the lights")) {
    bike_d = (short)(STOP_D_Q2 - 140 * 4);
  } else if (IS("before the corner")) {
    bike_d = (short)(JD_Q2 - MOUTH_HALF_Q2 - 60 * 4);
    bike_x = 200 * 4;
    pass_everyone(1);
  } else {
    return 0;
  }
  return 1;
}

int spec_when(const char *words, double v) {
  int i, r;
  if (!strncmp(words, "ride into ", 10)) return ride_into(words + 10);
  if (IS("pedal"))
    move_stick(BB_UP, v);
  else if (IS("coast"))
    move_stick(0, v);
  else if (IS("brake"))
    move_stick(BB_DOWN, v);
  else if (IS("steer left"))
    move_stick(BB_LEFT, v);
  else if (IS("steer right"))
    move_stick(BB_RIGHT, v);
  else if (IS("throw")) {
    throw_paper(SIDE_R, 0);
  } else if (IS("throw at letterbox")) {
    r = find_right_house(1, 0);
    throw_at(r, 0);
  } else if (IS("throw at doorstep")) {
    r = find_right_house(1, 0);
    throw_at(r, 15 * 4);
  } else if (IS("throw past the middle of the door")) {
    r = find_right_house(1, 0);
    throw_at(r, (int)lround(v * LOT_PX * 4.0));
  } else if (IS("throw at same letterbox")) {
    r = find_right_house(1, 1);
    throw_at(r, 0);
  } else if (IS("throw at sample box")) {
    r = find_right_house(0, 0);
    bike_x = (short)(BOX_X_R - FLY_Q2);
    throw_at(r, BOX_D_Q2);
  } else if (IS("miss a subscriber")) {
    for (r = 0; r < ROWS && !(house_st[SIDE_L][r] & HF_SUB); ++r);
    if (r == ROWS) broken("no subscriber");
    house_st[SIDE_L][r] &= (unsigned char)~HF_DONE;
    judged = (unsigned char)r;
    judge_d = door_d_q2(judged);
    bike_d = (short)(door_d_q2((unsigned char)r) + 201 * 4);
    judge_houses();
  } else if (IS("dog wakes")) {
    bike_x = RIDE_R;
    put_hz(HZ_DOG, SIDE_L, 260 * 4);
  } else if (IS("sprinkler wakes")) {
    put_hz(HZ_SPRINKLER, SIDE_L, 510 * 4);
  } else if (IS("paper lands by it")) {
    if (haz_n > 0) dog_fetches(hazards[0].x, hazards[0].d);
  } else if (IS("steer round the corner")) {
    for (i = 0; i < 600 && !turned; ++i) {
      int left = in_junction() && bike_d > JD_Q2 - 30 * 4 && heading < 960;
      hold(1, left ? BB_LEFT : 0);
      frames(1);
    }
    hold(1, 0);
    if (!turned) broken("did not turn onto new street");
  } else if (IS("finish the day")) {
    pass_everyone(0);
    bike_d = END_D_Q2;
    frames(1);
  } else if (IS("finish the day with nobody missed")) {
    pass_everyone(1);
    tally[T_LBOX] = 1;
    bike_d = END_D_Q2;
    frames(1);
  } else if (IS("finish the week")) {
    pass_everyone(0);
    tally[T_MISSES] = 1;
    bike_d = END_D_Q2;
    frames(1);
    for (i = 0; i < 2000 && state != ST_WEEK; ++i) frames(1);
    if (state != ST_WEEK) broken("week did not finish");
  } else if (IS("hit a canal target")) {
    int x = QUAY_MID + (int)lround(95.0 * 4.0 * (1.0 + v));
    start_canal();
    bike_x = (short)(x - FLY_Q2);
    targ_n = 1;
    targets[0].x = (short)x;
    targets[0].d = (short)(bike_d + 40 + (speed / 10));
    targets[0].vd = 0;
    targets[0].hit = 0;
    throw_cd[SIDE_R] = 0;
    canal_throw(SIDE_R, 0);
    for (i = 0; i < 40; ++i) update_canal();
  } else if (IS("second rider joins")) {
    join_tandem();
  } else if (IS("press")) {
    tap(1, BB_FIRE);
  } else {
    return 0;
  }
  return 1;
}

static double sample_win_rate(void) {
  int trial, s, r, won = 0, tried = 0;
  for (trial = 0; trial < 40; ++trial) {
    for (s = 0; s < 2; ++s) {
      for (r = 0; r < ROWS; ++r) {
        if (is_house(street[s][r]) && !(house_st[s][r] & HF_SUB)) {
          ++tried;
          if (bb_rnd() < 154) ++won;
        }
      }
    }
  }
  return tried ? (100.0 * won / tried) : 0.0;
}

int spec_fact(const char *words, double *v) {
  int s, r;
  if (IS("lives"))
    *v = lives;
  else if (IS("score"))
    *v = (double)score;
  else if (IS("second score"))
    *v = (double)score2;
  else if (IS("day"))
    *v = day + 1;
  else if (IS("week"))
    *v = week;
  else if (IS("subscribers"))
    *v = subscribers_count();
  else if (IS("hearts")) {
    int found = -1;
    for (s = 0; s < 2 && found < 0; ++s)
      for (r = 0; r < ROWS && found < 0; ++r)
        if ((house_st[s][r] & HF_SUB) && (house_st[s][r] & (HF_DONE | HF_SAD)))
          found = house_st[s][r] & HF_HEARTS;
    for (s = 0; s < 2 && found < 0; ++s)
      for (r = 0; r < ROWS && found < 0; ++r)
        if (house_st[s][r] & HF_SUB) found = house_st[s][r] & HF_HEARTS;
    if (found < 0) return 0;
    *v = found;
  } else if (IS("papers"))
    *v = papers;
  else if (IS("letterboxes"))
    *v = tally[T_LBOX];
  else if (IS("run"))
    *v = run_multiple();
  else if (IS("speed"))
    *v = speed / (LOT_PX * 10.0);
  else if (IS("speed on the road"))
    *v = (splash_t ? (speed * 0.6) : (double)speed) / (LOT_PX * 10.0);
  else if (IS("across"))
    *v = (double)(bike_x - CURB_L) / (CURB_R - CURB_L);
  else if (IS("drifts"))
    *v = steer_v == 0 ? 0 : (steer_v > 0 ? 2 : 4);
  else if (IS("houses the paper flew on"))
    *v = (double)last_flew_q2 / LOT_Q2;
  else if (IS("fallen"))
    *v = state == ST_CRASH;
  else if (IS("game over"))
    *v = state == ST_OVER;
  else if (IS("continue offered"))
    *v = (state == ST_OVER && cont_t > 0);
  else if (IS("canal ride"))
    *v = state == ST_CANAL;
  else if (IS("it moves") || IS("it chases"))
    *v = (haz_n > 0 && hazards[0].phase == PH_GO);
  else if (IS("it drives on"))
    *v = (haz_n > 0 && hazards[0].phase == PH_AWAY);
  else if (IS("it swings out by"))
    *v = abs(hazards[0].x - hz_x[hazards[0].kind][hazards[0].side]) /
         (double)(CURB_R - CURB_L);
  else if (IS("bell"))
    *v = (hazards[0].flags & HZF_RANG) != 0;
  else if (IS("houses it went"))
    *v = abs(hazards[0].d - it_from) / (double)LOT_Q2;
  else if (IS("it runs")) {
    hz_velocity(&hazards[0]);
    *v = abs(vd) * 50 / 4.0 / LOT_PX;
  } else if (IS("it sprays"))
    *v = (haz_n > 0 && hazards[0].phase == PH_GO);
  else if (IS("green"))
    *v = light_is_green();
  else if (IS("on new street"))
    *v = turned;
  else if (IS("fog"))
    *v = (weather_now() == W_FOG);
  else if (IS("cars and buses that drive into each other"))
    *v = through_each_other(0);
  else if (IS("riders who ride through a car, a bus or a dog"))
    *v = through_each_other(1);
  else if (IS("houses you pass just riding on")) {
    int i, t, x = bike_x;
    double all = 0;
    for (i = 0; i < 100; ++i) {
      begin_day();
      state = ST_PLAY;
      bike_x = (short)x;
      for (t = 0; t < 3000 && state == ST_PLAY && bike_d < JD_Q2; ++t)
        frames(1);
      all += (double)bike_d / LOT_Q2;
    }
    *v = all / 100.0;
  } else if (IS("won over of a hundred samples"))
    *v = sample_win_rate();
  else if (IS("seconds between riders coming toward you"))
    *v = cycle_gap_frames(SIDE_L) / 50.0;
  else if (IS("seconds between riders ahead"))
    *v = cycle_gap_frames(SIDE_R) / 50.0;
  else
    return 0;
  return 1;
}

const char *spec_place(int row, int column) {
  int at = column - 1;
  int i;
  if (at < 0 || at >= ROWS) return "nothing";
  if (street_map) {
    unsigned char c;
    if (row != 1 && row != 2) return "nothing";
    c = street[row - 1][at];
    switch (c) {
    case TILE_MAP_SUBSCRIBER:
      return "subscriber";
    case TILE_MAP_NEIGHBOUR:
      return "neighbour";
    case TILE_MAP_SUBSCRIBER_DRIVE:
      return "subscriber with driveway";
    case TILE_MAP_NEIGHBOUR_DRIVE:
      return "neighbour with driveway";
    case TILE_MAP_PARK:
      return "park";
    case TILE_MAP_BAKERY:
      return "bakery";
    case TILE_MAP_SIDE_STREET:
      return "side street";
    case TILE_MAP_BRIDGE:
      return "bridge";
    case TILE_MAP_ROUND_TOWER:
      return "round tower";
    case TILE_MAP_CORNER:
      return "corner to turn into";
    case TILE_MAP_CORNER_HOUSE:
      return "corner house";
    case TILE_MAP_CHURCH:
      return "church";
    case TILE_MAP_SQUARE:
      return "palace square";
    default:
      return "nothing";
    }
  }
  if (row == 3) {
    bb_room_get(TODAY, BB_SPARE);
    for (i = 0; i < 20; ++i) {
      unsigned char t = HOUSE_AT(at)[i];
      if (t == TILE_MAP_ONCOMING_CAR || t == TILE_MAP_ONCOMING_BUS)
        return "oncoming car";
    }
    return "nothing";
  }
  if (row == 1 || row == 2 || row == 4 || row == 5) {
    unsigned char side = (row <= 2) ? SIDE_L : SIDE_R;
    unsigned char riding = (row == 2 || row == 4) ? 1 : 0;
    bb_room_get(TODAY, BB_SPARE);
    for (i = side ? 10 : 0; i < (side ? 20 : 10); ++i) {
      unsigned char k = (unsigned char)(HOUSE_AT(at)[i] - TILE_MAP_CAR);
      if (k <= HZ_TOURIST && k != HZ_CROSSCAR && k != HZ_BUS &&
          hz_is_rider(k) == riding) {
        switch (k) {
        case HZ_CAR:
          return "car in a driveway";
        case HZ_DOG:
          return "dog";
        case HZ_SPRINKLER:
          return "sprinkler";
        case HZ_BLADER:
          return "skater";
        case HZ_VAN:
          return "van";
        case HZ_PUDDLE:
          return "puddle";
        case HZ_PIGEONS:
          return "pigeons";
        case HZ_CART:
          return "newsstand cart";
        case HZ_STALL:
          return "stall";
        case HZ_WALKER:
          return "walker";
        case HZ_CYCLIST:
          return "cyclist";
        case HZ_TOURIST:
          return "tourists";
        default:
          return "nothing";
        }
      }
    }
  }
  return "nothing";
}
