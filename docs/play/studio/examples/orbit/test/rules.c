/* Orbit's rules (blip-spec's orbit.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

static int count_foes(void) {
  int i, n = 0;
  for (i = 0; i < MAX_FOES; ++i)
    if (f_st[i] != F_OFF) ++n;
  return n;
}

static void quiet_spawns(void) {
  sw_spawned = 0;
  sw_timer = 60000u;
  by_phase = 3;
  by_timer = 0;
  rock_t = 0;
  gate_t = 0;
}

/* The card before a stop is ours, not the rules': its time does not count. */
static void read_card(void) {
  while (gstate == ST_BRIEF) frames(1);
}

void spec_start(void) {
  tap(1, BB_FIRE);
  read_card();
  quiet_spawns();
}

static int came[3]; /* rocks and gates, by kind */

void spec_wait(double secs) {
  int n = (int)lround(secs * 50), i;
  while (n--) {
    unsigned char was[MAX_HAZ];
    memcpy(was, h_kind, MAX_HAZ);
    read_card();
    frames(1);
    for (i = 0; i < MAX_HAZ; ++i) came[h_kind[i]] += !was[i] && h_kind[i];
  }
  read_card();
}

static double ang_to_hours(unsigned int a) {
  double h = fmod((a / 65536.0) * 12.0 + 3.0, 12.0);
  if (h < 0.0) h += 12.0;
  if (h < 0.001) h = 12.0;
  return h;
}

static void point_dir(int bits, double secs) {
  hold(1, bits);
  frames((int)lround(secs * 50));
  hold(1, 0);
}

static void shoot_target(unsigned int ang, int r) {
  int i, n;
  for (i = 0; i < MAX_SHOTS; ++i) sh_on[i] = 0;
  sh_on[0] = dbl_shot ? 2 : 1;
  sh_ang[0] = ang;
  sh_r[0] = r + 29;
  for (n = 0; n < 4; ++n) {
    frames(1);
    if (!sh_on[0]) return;
  }
}

/* Foe i on a spiral, just where it passes this depth, and there at the angle. */
static void put_on_way(int i, unsigned int ang, int r) {
  int at = 0;
  while (at < 128 && way_out[PAT_S][at] * 8 < r) ++at;
  f_st[i] = F_ENTER;
  f_pat[i] = PAT_S;
  f_flags[i] = FF_FIRED;
  f_t[i] = (unsigned int)at << 8;
  f_from[i] = ang - ((unsigned int)way_turn[PAT_S][at] << 8);
  f_ang[i] = ang;
  f_r[i] = r;
}

static int aside; /* how far beside a foe its shot goes */

static void shoot_one_foe(double depth) {
  int i, r = (int)lround(depth * 1024.0);
  for (i = 0; i < MAX_FOES; ++i) {
    if (f_st[i] != F_OFF) break;
  }
  if (i == MAX_FOES) {
    /* No foe present: spawn one standalone foe without triggering wave clear */
    sw_spawned = 0;
    sw_timer = 60000u;
    i = 0;
    f_swirl[0] = 3;
    foe_cap = 1;
  }
  put_on_way(i, p_ang[0], r);
  shoot_target(p_ang[0] + aside, r);
}

static int find_hazard(unsigned char kind) {
  int i;
  for (i = 0; i < MAX_HAZ; ++i)
    if (h_kind[i] == kind) return i;
  return -1;
}

static int find_buoy(int middle) {
  if (middle) return by_on[1] ? 1 : -1;
  if (by_on[0]) return 0;
  if (by_on[2]) return 2;
  return -1;
}

int spec_given(const char *words, double v) {
  int i, n = (int)lround(v);
  if (IS("whole swirls in a row")) {
    swirl_streak = (unsigned char)n;
  } else if (IS("foes")) {
    clear_entities();
    sw_spawned = 4;
    sw_timer = 0;
    by_phase = 0;
    by_timer = 0;
    retreat_t = 0;
    dive_t = wave_dive_frames(wave);
    sw_settled[3] = 1;
    foe_cap = (unsigned char)n;
    for (i = 0; i < n && i < MAX_FOES; ++i) {
      f_st[i] = F_SETTLED;
      f_swirl[i] = 3;
      f_ang[i] = (unsigned int)((unsigned int)i * 8192u);
      f_home[i] = f_ang[i];
      f_r[i] = 180;
    }
  } else if (IS("wave goes on by itself")) {
    start_wave(wave);
  } else if (IS("ship cannot be hurt")) {
    invuln_t = 60000u;
  } else if (IS("shots go hours aside") || IS("star hours aside")) {
    aside = (int)lround(v * 65536 / 12);
  } else if (IS("bolt ahead") || IS("bolt hours aside")) {
    for (i = 0; i < MAX_BOLTS; ++i) {
      if (!b_on[i]) {
        b_on[i] = 1;
        b_ang[i] =
          p_ang[0] + (IS("bolt ahead") ? 0 : (int)lround(v * 65536 / 12));
        b_r[i] = (int)lround((IS("bolt ahead") ? v : 0.34) * 1024.0);
        break;
      }
    }
  } else if (IS("wave")) {
    start_wave((unsigned char)n);
    quiet_spawns();
  } else if (IS("stop")) {
    start_wave((unsigned char)((n - 1) * 3 + 1));
    quiet_spawns();
  } else if (IS("cannon")) {
    p_cannon[0] = (unsigned char)lround(v * CANNON_MAX);
  } else if (IS("second cannon")) {
    p_cannon[1] = (unsigned char)lround(v * CANNON_MAX);
  } else if (IS("rock ahead")) {
    unsigned char idx = spawn_hazard(H_ROCK, p_ang[0], 0);
    if (idx < MAX_HAZ) h_r[idx] = (int)lround(v * 1024.0);
  } else if (IS("rock hours aside")) {
    i = spawn_hazard(H_ROCK, p_ang[0] + (int)lround(v * 65536 / 12), 0);
    h_r[i] = 348;
  } else if (IS("diver hours aside")) {
    spec_when("foe dives", 1);
    refresh_wave_cache();
    for (i = 0; i < 300 && f_r[0] < 1010; ++i) dive(0);
    f_from[0] += p_ang[0] + (int)lround(v * 65536 / 12) - f_ang[0];
    f_flags[0] |= FF_FIRED;
    f_t[0] = 0;
    memset(b_on, 0, sizeof b_on);
  } else if (IS("gate ahead")) {
    unsigned char idx = spawn_hazard(H_GATE, p_ang[0], 0);
    if (idx < MAX_HAZ) h_r[idx] = (int)lround(v * 1024.0);
  } else if (IS("double shot")) {
    dbl_shot = (unsigned char)(v != 0);
  } else if (IS("shield")) {
    shield = (unsigned char)(v != 0);
  } else if (IS("score")) {
    score = (unsigned long)llround(v);
    next_extra = 20000UL;
    while (next_extra <= score) next_extra += 50000UL;
  } else if (IS("whole swirls got")) {
    whole_swirls_got = (unsigned char)n;
  } else if (IS("gates opened")) {
    gates_opened = (unsigned char)n;
  } else if (IS("rock hits")) {
    rock_hits = (unsigned char)n;
  } else if (IS("lives")) {
    lives = (unsigned char)n;
  } else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int i, n = (int)lround(v);
  if (IS("point right"))
    point_dir(BB_RIGHT, v);
  else if (IS("point up"))
    point_dir(BB_UP, v);
  else if (IS("point left"))
    point_dir(BB_LEFT, v);
  else if (IS("point down"))
    point_dir(BB_DOWN, v);
  else if (IS("fire"))
    tap(1, BB_FIRE);
  else if (IS("hold fire")) {
    hold(1, BB_FIRE);
    frames((int)lround(v * 50));
    hold(1, 0);
  } else if (IS("shoot foe")) {
    shoot_one_foe(v);
  } else if (IS("shoot foes")) {
    for (i = 0; i < n; ++i) shoot_one_foe(0.5);
  } else if (IS("swirl comes")) {
    clear_entities();
    sw_spawned = 0;
    sw_timer = dive_t = 60000u;
    spawn_swirl_at(0, way_in((wave - 1) % 3, 0), 0);
  } else if (IS("shoot whole swirl")) {
    int r = (int)lround(v * 1024.0);
    clear_entities();
    sw_spawned = 0;
    sw_timer = 60000u;
    spawn_swirl_at(0, PAT_S, 0);
    for (i = 0; i < MAX_FOES; ++i) {
      if (f_st[i] != F_OFF) {
        put_on_way(i, p_ang[0], r);
        shoot_target(p_ang[0], r);
      }
    }
  } else if (IS("catch star")) {
    star_t = STAR_FALL;
    star_ang = p_ang[0] + aside;
    frames(1);
  } else if (IS("foe glows")) {
    clear_entities();
    sw_spawned = 0;
    sw_timer = 60000u;
    foe_cap = 1;
    f_st[0] = F_GLOW;
    f_swirl[0] = 3;
    f_t[0] = 50u;
    f_ang[0] = (unsigned int)(p_ang[0] + 32768u);
    f_r[0] = 180;
  } else if (IS("foe dives")) {
    clear_entities();
    sw_spawned = 0;
    sw_timer = 60000u;
    foe_cap = 1;
    f_swirl[0] = 3;
    f_ang[0] = (unsigned int)(p_ang[0] + 32768u);
    f_r[0] = 180;
    start_dive(0);
  } else if (IS("fire cannon")) {
    tap(1, BB_UP | BB_DOWN);
  } else if (IS("lane lights for rock")) {
    spawn_hazard(H_ROCK, p_ang[0], 1);
  } else if (IS("shoot rock")) {
    i = find_hazard(H_ROCK);
    if (i < 0) broken("no rock to shoot");
    shoot_target(h_ang[i], h_r[i]);
  } else if (IS("shoot post") || IS("shoot other post")) {
    unsigned int post_ang = 0;
    i = find_hazard(H_GATE);
    if (i < 0) broken("no gate to shoot");
    if (h_posts[i] & 1)
      post_ang = (unsigned int)(h_ang[i] - GATE_HALF);
    else if (h_posts[i] & 2)
      post_ang = (unsigned int)(h_ang[i] + GATE_HALF);
    else
      broken("no post left");
    shoot_target(post_ang, h_r[i]);
  } else if (IS("shoot side buoy") || IS("shoot other side buoy")) {
    i = find_buoy(0);
    if (i < 0) broken("no side buoy");
    shoot_target(by_ang[i], by_r[i]);
  } else if (IS("shoot middle buoy")) {
    i = find_buoy(1);
    if (i < 0) broken("no middle buoy");
    shoot_target(by_ang[i], by_r[i]);
  } else if (IS("foe hits you")) {
    foe_cap = MAX_FOES;
    f_swirl[31] = 3;
    f_r[31] = 160;
    start_dive(31);
    f_turn[31] = 0; /* straight on, but for its sway */
    f_from[31] = p_ang[0] + 2760u;
    f_t[31] = 205u << 8; /* just before the rim */
    frames(2);
    f_st[31] = F_OFF;
  } else if (IS("bolt hits you")) {
    b_on[MAX_BOLTS - 1] = 1;
    b_ang[MAX_BOLTS - 1] = p_ang[0];
    b_r[MAX_BOLTS - 1] = 975;
    frames(2);
  } else if (IS("rock hits you")) {
    unsigned char idx = spawn_hazard(H_ROCK, p_ang[0], 0);
    if (idx < MAX_HAZ) h_r[idx] = 975;
    frames(2);
  } else if (IS("gate hits you")) {
    unsigned char idx = spawn_hazard(H_GATE, p_ang[0], 0);
    if (idx < MAX_HAZ) h_r[idx] = 975;
    frames(2);
  } else if (IS("second pilot joins")) {
    tap(2, BB_FIRE);
  } else if (IS("fire both cannons")) {
    hold(1, BB_UP | BB_DOWN);
    hold(2, BB_UP | BB_DOWN);
    frames(1);
    hold(1, 0);
    hold(2, 0);
    frames(1);
  } else if (IS("clear the wave")) {
    clear_entities();
    sw_spawned = 4;
    sw_timer = 0;
    frames(1);
    if (gstate == ST_PLAY) frames(1); /* foes move every other frame */
    if (gstate == ST_WAVE_CLEAR) frames(42);
  } else if (IS("shoot flights")) {
    int k, f, guard = 0;
    while (gstate != ST_BONUS) {
      frames(1);
      if (++guard > 400) broken("bonus flight never began");
    }
    for (f = 0; f < 4; ++f) {
      if (f < n) {
        for (k = 0; k < 8; ++k) {
          if (f_st[k] == F_OFF) continue;
          put_on_way(k, p_ang[0], 512);
          shoot_target(p_ang[0], 512);
        }
      }
      guard = 0;
      while (gstate == ST_BONUS && bn_flight == f) {
        frames(1);
        if (++guard > 300) broken("bonus flight stuck");
      }
    }
    guard = 0;
    while (gstate != ST_FRIEND) {
      frames(1);
      if (++guard > 100) broken("friend phase never began");
    }
  } else if (IS("press")) {
    tap(1, BB_FIRE);
    read_card();
  } else
    return 0;
  return 1;
}

static double min_lane_hours(void) {
  int i;
  unsigned int best_d = 32768u, d;
  clear_entities();
  spawn_hazard(H_ROCK, 0u, 1);
  for (i = 0; i < 400; ++i) {
    unsigned int a = pick_lane_ang();
    d = ang_dist(a, 0u);
    if (d < best_d) best_d = d;
  }
  clear_entities();
  return best_d / (65536.0 / 12.0);
}

const char *spec_place(int row, int column) {
  static const char *const names[4] = {"spiral", "loop", "eight", "edge"};
  if (row >= 1 && row <= 3 && column >= 2 && column <= 8 && (column & 1) == 0) {
    return names[way_in(row - 1, (column >> 1) - 1)];
  }
  return "nothing";
}

int spec_fact(const char *words, double *v) {
  int i, n;
  unsigned char s = stop_idx(wave);
  if (IS("lives"))
    *v = lives;
  else if (IS("seconds you last standing still")) {
    int t, all = 0;
    n = lives;
    for (i = 0; i < 100; ++i) {
      lives = n;
      invuln_t = 0;
      start_wave(wave);
      for (t = 0; t < 3000 && lives == n; ++t, ++all) frames(1);
    }
    *v = all / 50.0 / 100.0;
  } else if (IS("score"))
    *v = (double)score;
  else if (IS("wave"))
    *v = wave;
  else if (IS("stop"))
    *v = s + 1;
  else if (IS("ship"))
    *v = ang_to_hours(p_ang[0]);
  else if (IS("cannon"))
    *v = (double)p_cannon[0] / CANNON_MAX;
  else if (IS("double shot"))
    *v = dbl_shot ? 1 : 0;
  else if (IS("shield"))
    *v = shield ? 1 : 0;
  else if (IS("speed"))
    *v = abs(p_vel[0]);
  else if (IS("shots")) {
    for (n = i = 0; i < MAX_SHOTS; ++i) n += sh_on[i] != 0;
    *v = n;
  } else if (IS("foes"))
    *v = count_foes();
  else if (IS("settled foes")) {
    for (n = i = 0; i < MAX_FOES; ++i) n += (f_st[i] == F_SETTLED);
    *v = n;
  } else if (IS("seconds between its foes"))
    *v = 6.0 / 50.0;
  else if (IS("star"))
    *v = star_t != 0;
  else if (IS("hours to the star"))
    *v = ang_dist(star_ang, p_ang[0]) / (65536.0 / 12.0);
  else if (IS("run"))
    *v = current_run();
  else if (IS("diving")) {
    for (n = i = 0; i < MAX_FOES; ++i)
      if (f_st[i] == F_DIVE) n = 1;
    *v = n;
  } else if (IS("bolts"))
    *v = count_bolts();
  else if (IS("seconds between dives"))
    *v = wave_dive_frames(wave) / 50.0;
  else if (IS("seconds between dives of the last five"))
    *v = (wave_dive_frames(wave) >> 1) / 50.0;
  else if (IS("seconds between dives while swirls come"))
    *v = ((wave_dive_frames(wave) * 3u) >> 1) / 50.0;
  else if (IS("cannon shots"))
    *v = (cn_on[0] != 0) + (cn_on[1] != 0);
  else if (IS("hours swept"))
    *v = cn_sweep[0] / (65536.0 / 12.0);
  else if (IS("rock moves")) {
    i = find_hazard(H_ROCK);
    *v = (i >= 0 && h_st[i] == HS_MOVE) ? 1 : 0;
  } else if (IS("hours between two lanes"))
    *v = min_lane_hours();
  else if (IS("rocks")) {
    for (n = i = 0; i < MAX_HAZ; ++i)
      if (h_kind[i] == H_ROCK) ++n;
    *v = n;
  } else if (IS("rock hits"))
    *v = rock_hits;
  else if (IS("gate half width"))
    *v = GATE_HALF / (65536.0 / 12.0);
  else if (IS("gates opened"))
    *v = gates_opened;
  else if (IS("gates")) {
    for (n = i = 0; i < MAX_HAZ; ++i)
      if (h_kind[i] == H_GATE) ++n;
    *v = n;
  } else if (IS("buoys"))
    *v = count_buoys();
  else if (IS("flying"))
    *v = (gstate == ST_PLAY && dead_t == 0) ? 1 : 0;
  else if (IS("pilots"))
    *v = two_player ? 2 : 1;
  else if (IS("bonus flight"))
    *v = (gstate == ST_BONUS) ? 1 : 0;
  else if (IS("pace"))
    *v = wave_pace(wave) / 1000.0;
  else if (IS("divers at once"))
    *v = wave_max_divers(wave);
  else if (IS("most bolts"))
    *v = wave_max_bolts(wave);
  else if (IS("home"))
    *v = (gstate == ST_HOME) ? 1 : 0;
  else if (IS("rocks that came"))
    *v = came[H_ROCK];
  else if (IS("gates that came"))
    *v = came[H_GATE];
  else if (IS("rocks come"))
    *v = room_rocks[ROOM_STOP_1 + s] != 0;
  else if (IS("gates come"))
    *v = room_gates[ROOM_STOP_1 + s] != 0;
  else if (IS("mirrored"))
    *v = room_mirror[ROOM_STOP_1 + s];
  else if (IS("ring draws in"))
    *v = room_narrow[ROOM_STOP_1 + s];
  else if (IS("dust"))
    *v = room_dust[ROOM_STOP_1 + s];
  else if (IS("first swirl after"))
    *v = room_first[ROOM_STOP_1 + s] / 50.0;
  else if (IS("seconds from first swirl to second"))
    *v = room_next[ROOM_STOP_1 + s] / 50.0;
  else if (IS("seconds from second swirl to third"))
    *v = room_third[ROOM_STOP_1 + s] / 50.0;
  else if (IS("seconds between rocks"))
    *v = rand_interval(room_rocks[ROOM_STOP_1 + s]) / 50.0;
  else if (IS("seconds between gates"))
    *v = rand_interval(room_gates[ROOM_STOP_1 + s]) / 50.0;
  else if (IS("whole swirls asked for"))
    *v =
      (room_wish[ROOM_STOP_1 + s] == 1) ? room_wish_count[ROOM_STOP_1 + s] : 0;
  else if (IS("rock hits allowed"))
    *v =
      (room_wish[ROOM_STOP_1 + s] == 2) ? room_wish_count[ROOM_STOP_1 + s] : 0;
  else if (IS("gates asked for"))
    *v =
      (room_wish[ROOM_STOP_1 + s] == 3) ? room_wish_count[ROOM_STOP_1 + s] : 0;
  else if (IS("ships that may be lost"))
    *v =
      (room_wish[ROOM_STOP_1 + s] == 4) ? room_wish_count[ROOM_STOP_1 + s] : 0;
  else if (IS("full cannons asked for"))
    *v =
      (room_wish[ROOM_STOP_1 + s] == 5) ? room_wish_count[ROOM_STOP_1 + s] : 0;
  else if (IS("friend sends shield"))
    *v = (room_gift[ROOM_STOP_1 + s] == 1) ? 1 : 0;
  else if (IS("friend sends double shot"))
    *v = (room_gift[ROOM_STOP_1 + s] == 2) ? 1 : 0;
  else if (IS("friend sends full cannon"))
    *v = (room_gift[ROOM_STOP_1 + s] == 3) ? 1 : 0;
  else if (IS("friend sends slower wave"))
    *v = (room_gift[ROOM_STOP_1 + s] == 4) ? 1 : 0;
  else
    return 0;
  return 1;
}
