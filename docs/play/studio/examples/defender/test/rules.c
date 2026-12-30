/* Defender's rules (blip-spec's defender.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define NEVER 30000
#define TRIES 4000

static const char *const KINDS[3] = {"squid", "crab", "octopus"};

static int held, safe, dives, sank, first_bomb;
static double dive_from_x, dive_from_y;

static void calm(void) {
  first_bomb = bomb_t;
  bomb_t = NEVER;
  utimer = NEVER;
  dive_t = NEVER;
}

static void step_frame(void) {
  int flying = don;
  if (held) march_ms = 0;
  if (safe) clear_bombs();
  frames(1);
  if (!flying && don) ++dives;
}

static void hold_secs(int bits, double secs) {
  int n = (int)lround(secs * 50.0);
  hold(1, bits);
  while (n-- > 0) step_frame();
  hold(1, 0);
}

static void shot_at(int x, int y) {
  shot_on = 1;
  shotx = (short)((x - 4) << 4);
  shoty = (short)(y << 4);
  step_frame();
}

static void put_diver(int kind, int x, int y) {
  don = 1;
  dkind = (unsigned char)kind;
  dx = (short)(x << 4);
  dy = (short)(y << 4);
  dive_from_x = x;
  dive_from_y = y;
}

static void shoot_kind(int kind) {
  int r, c;
  for (r = 0; r < arows; ++r) {
    if (row_kind[r] != kind) continue;
    for (c = 0; c < acols; ++c) {
      if (grid[r][c]) {
        shot_at(fx + c * ALIEN_DX + ALIEN_W / 2, fy + r * ALIEN_DY + 8);
        return;
      }
    }
  }
  broken("no invader of that kind");
}

static void shoot_boss(void) {
  int bx_px = bossx >> 4;
  if (bx_px < 0) bx_px = 0;
  if (bx_px > FIELD_W - BOSS_W) bx_px = FIELD_W - BOSS_W;
  bossx = (short)(bx_px << 4);
  shot_at(bx_px + BOSS_W / 2, boss_y_px() + BOSS_H / 2);
}

void spec_start(void) {
  held = 1;
  safe = 0;
  dives = 0;
  sank = 0;
  dive_from_x = dive_from_y = 0.0;
  tap(1, BB_FIRE);
  calm();
}

void spec_wait(double secs) {
  int n = (int)lround(secs * 50.0);
  while (n-- > 0) step_frame();
}

int spec_given(const char *words, double v) {
  int r, c, s, n = (int)v, kept = 0;
  if (IS("wave")) {
    wave = (unsigned char)n;
    start_wave();
    calm();
  } else if (IS("lives")) {
    lives = (unsigned char)n;
  } else if (IS("score")) {
    score10 = (unsigned short)lround(v / 10.0);
    next_life = 500;
    while (next_life <= score10) next_life += 1000;
  } else if (IS("hits in a row")) {
    streak = (unsigned char)n;
  } else if (IS("across")) {
    px = (short)lround((v * FIELD_W - ALIEN_W / 2.0) * 16.0);
  } else if (IS("invaders")) {
    falive = 0;
    for (r = 0; r < arows; ++r) {
      for (c = 0; c < acols; ++c) {
        if (kept < n) {
          grid[r][c] = 1;
          ++kept;
          ++falive;
        } else
          grid[r][c] = 0;
      }
    }
  } else if (IS("shield blocks")) {
    for (s = 0; s < 4; ++s) {
      for (r = 0; r < 3; ++r) {
        for (c = 0; c < 4; ++c) {
          shield[s][r][c] = (unsigned char)(kept < n ? 1 : 0);
          ++kept;
        }
      }
    }
    draw_shields();
  } else if (IS("next dive")) {
    dive_t = (unsigned short)lround(v * 50.0);
  } else if (IS("lance is loaded")) {
    lance = 1;
  } else if (IS("ray came")) {
    ray_used = 1;
  } else if (IS("invaders march")) {
    held = 0;
    sank = fy;
  } else if (IS("grace for the cannon")) {
    safe = 1;
  } else {
    return 0;
  }
  return 1;
}

int spec_when(const char *words, double v) {
  int i, r, c, lr, lc, lowest, to, from;
  if (IS("left"))
    hold_secs(BB_LEFT, v);
  else if (IS("right"))
    hold_secs(BB_RIGHT, v);
  else if (IS("dodge")) {
    int n = (int)lround(v * 50.0);
    for (i = 0; i < n; ++i) {
      hold(1, ((i / 8) & 1) ? BB_RIGHT : BB_LEFT);
      step_frame();
    }
    hold(1, 0);
  } else if (IS("fire") || IS("press")) {
    hold(1, BB_FIRE);
    step_frame();
    hold(1, 0);
    step_frame();
  } else if (IS("hold fire")) {
    hold_secs(BB_FIRE, v);
  } else if (IS("shoot squid"))
    shoot_kind(0);
  else if (IS("shoot crab"))
    shoot_kind(1);
  else if (IS("shoot octopus"))
    shoot_kind(2);
  else if (IS("shoot squid diver")) {
    put_diver(0, 60, 300);
    shot_at(60 + ALIEN_W / 2, 310);
  } else if (IS("shoot crab diver")) {
    put_diver(1, 60, 300);
    shot_at(60 + ALIEN_W / 2, 310);
  } else if (IS("shoot octopus diver")) {
    put_diver(2, 60, 300);
    shot_at(60 + ALIEN_W / 2, 310);
  } else if (IS("shoot every invader")) {
    lr = lc = -1;
    for (r = 0; r < arows; ++r)
      for (c = 0; c < acols; ++c)
        if (grid[r][c]) {
          lr = r;
          lc = c;
        }
    if (lr < 0) broken("no invaders left");
    for (r = 0; r < arows; ++r)
      for (c = 0; c < acols; ++c)
        grid[r][c] = (unsigned char)(r == lr && c == lc);
    falive = 1;
    shot_at(fx + lc * ALIEN_DX + ALIEN_W / 2, fy + lr * ALIEN_DY + 8);
  } else if (IS("shoot up a full column")) {
    px = (short)(fx << 4);
    hold_secs(BB_FIRE, 0.02);
    hold_secs(0, 1.3);
  } else if (IS("shoot saucer")) {
    if (ustate == UFO_OFF) {
      send_ufo();
      ux = 200 << 4;
    }
    shot_at((ux >> 4) + UFO_W / 2, UFO_Y + 8);
  } else if (IS("shoot shield")) {
    shot_at(SHIELD_X0 + 4, SHIELD_Y + 2 * SHIELD_SZ + 4);
  } else if (IS("shoot mothership")) {
    shoot_boss();
  } else if (IS("shoot mothership down")) {
    while (boss_on) shoot_boss();
  } else if (IS("invaders reach the edge")) {
    from = fy;
    while (fy == from) step_fleet();
    sank = from;
  } else if (IS("invaders land") || IS("invaders reach the shields")) {
    lowest = 0;
    for (r = 0; r < arows; ++r)
      for (c = 0; c < acols; ++c)
        if (grid[r][c] && fy + r * ALIEN_DY + ALIEN_H > lowest)
          lowest = fy + r * ALIEN_DY + ALIEN_H;
    to = IS("invaders land") ? FIELD_H : SHIELD_Y + 14;
    fy = (short)(fy + (to - lowest));
    step_frame();
  } else if (IS("bombs fall")) {
    for (i = 0; i < (int)v; ++i) drop_bomb();
  } else if (IS("bomb falls at")) {
    bon[0] = 1;
    bx[0] = (short)lround((v * FIELD_W - 2.0) * 16.0);
    by[0] = (SHIELD_Y - 20) << 4;
    hold_secs(0, 1.0);
  } else if (IS("bomb hits shield")) {
    bon[0] = 1;
    bx[0] = (SHIELD_X0 + SHIELD_SZ) << 4;
    by[0] = (SHIELD_Y - 10) << 4;
    step_frame();
  } else if (IS("bomb hits you")) {
    bon[0] = 1;
    bx[0] = (short)(px + ((ALIEN_W / 2 - 2) << 4));
    by[0] = (FIELD_H - 24) << 4;
    step_frame();
  } else if (IS("saucer comes")) {
    send_ufo();
    ustate = UFO_FLY;
    ubomb_t = 151;
  } else if (IS("ray comes")) {
    ray_used = 0;
    send_ufo();
    ray_used = 1;
    ustate = UFO_TRACK;
    utimer = 200;
  } else if (IS("diver comes")) {
    put_diver(0, 240, 100);
  } else if (IS("diver hits you")) {
    put_diver(0, px >> 4, FIELD_H - 36);
    step_frame();
  } else if (IS("mothership comes")) {
    memset(grid, 0, sizeof grid);
    falive = 0;
    step_frame();
  } else {
    return 0;
  }
  return 1;
}

const char *spec_place(int row, int column) {
  int r = row - 1;
  int c = column / 2 - 1;
  if ((column & 1) == 0 && r >= 0 && r < arows && c >= 0 && c < acols)
    return KINDS[row_kind[r]];
  return "nothing";
}

int spec_fact(const char *words, double *v) {
  int i, s, r, c, n, any;
  if (IS("lives"))
    *v = lives;
  else if (IS("score"))
    *v = score10 * 10.0;
  else if (IS("wave"))
    *v = wave;
  else if (IS("invaders"))
    *v = falive;
  else if (IS("shields")) {
    n = 0;
    for (s = 0; s < 4; ++s) {
      any = 0;
      for (r = 0; r < 3; ++r)
        for (c = 0; c < 4; ++c)
          if (shield[s][r][c]) any = 1;
      n += any;
    }
    *v = n;
  } else if (IS("shield blocks")) {
    n = 0;
    for (s = 0; s < 4; ++s)
      for (r = 0; r < 3; ++r)
        for (c = 0; c < 4; ++c) n += shield[s][r][c] != 0;
    *v = n;
  } else if (IS("across"))
    *v = (px / 16.0 + ALIEN_W / 2.0) / FIELD_W;
  else if (IS("speed"))
    *v = (pvx / 16.0 * 50.0) / FIELD_W;
  else if (IS("lance is loaded"))
    *v = lance;
  else if (IS("hits in a row"))
    *v = streak;
  else if (IS("shots"))
    *v = shot_on ? 1.0 : 0.0;
  else if (IS("shot up"))
    *v = (FIELD_H - shoty / 16.0) / FIELD_H;
  else if (IS("times"))
    *v = streak_mult();
  else if (IS("bombs")) {
    n = 0;
    for (i = 0; i < MAX_BOMBS; ++i) n += bon[i] != 0;
    *v = n;
  } else if (IS("playing"))
    *v = state == ST_PLAY;
  else if (IS("game over"))
    *v = state == ST_OVER;
  else if (IS("seconds between steps"))
    *v = march_interval_ms() / 1000.0;
  else if (IS("invaders go"))
    *v = fdir > 0 ? 2.0 : 4.0;
  else if (IS("they sank"))
    *v = (double)(fy - sank) / FIELD_W;
  else if (IS("one drop"))
    *v = (double)march_drop_px() / FIELD_W;
  else if (IS("first bomb after"))
    *v = first_bomb / 50.0;
  else if (IS("seconds between bombs"))
    *v = next_bomb_frames() / 50.0;
  else if (IS("bombs from above you in a hundred")) {
    int above = 0;
    for (i = 0; i < TRIES; ++i) {
      clear_bombs();
      drop_bomb();
      above += abs((bx[0] >> 4) + 4 - (px >> 4) - ALIEN_W / 2) <= ALIEN_DX / 2;
    }
    clear_bombs();
    bomb_t = NEVER;
    *v = 100.0 * above / TRIES;
  } else if (IS("bomb speed"))
    *v = (double)bomb_spd_px / FIELD_W;
  else if (IS("saucer"))
    *v = ustate != UFO_OFF;
  else if (IS("saucer bombs"))
    *v = bon[UFO_BOMB] ? 1.0 : 0.0;
  else if (IS("charging"))
    *v = ustate == UFO_CHARGE;
  else if (IS("seconds between saucers"))
    *v = next_ufo_frames() / 50.0;
  else if (IS("rays in a hundred saucers")) {
    unsigned char saved_ray = ray_used, saved_u = ustate,
                  saved_ub = bon[UFO_BOMB];
    short saved_ux = ux;
    signed char saved_udir = udir;
    unsigned short saved_ut = utimer, saved_ubt = ubomb_t;
    int rays = 0;
    for (i = 0; i < TRIES; ++i) {
      ray_used = saved_ray;
      send_ufo();
      if (ustate == UFO_TRACK) ++rays;
    }
    ray_used = saved_ray;
    ustate = saved_u;
    bon[UFO_BOMB] = saved_ub;
    ux = saved_ux;
    udir = saved_udir;
    utimer = saved_ut;
    ubomb_t = saved_ubt;
    *v = 100.0 * rays / TRIES;
  } else if (IS("diver"))
    *v = don ? 1.0 : 0.0;
  else if (IS("diver fell")) {
    if (!don) return 0;
    *v = (dy / 16.0 - dive_from_y) / FIELD_W;
  } else if (IS("diver came nearer")) {
    if (!don) return 0;
    *v = fabs(dx / 16.0 - dive_from_x) / FIELD_W;
  } else if (IS("divers come")) {
    n = dives;
    dive_t = 1;
    hold_secs(0, 1.0);
    *v = dives > n;
    calm();
  } else if (IS("seconds you last standing still")) {
    held = 0;
    for (i = n = 0; i < 200; ++i) {
      start_wave();
      for (c = 0; c < 3000 && state == ST_PLAY; ++c, ++n) step_frame();
      state = ST_PLAY;
      lives = 3;
    }
    held = 1;
    calm();
    *v = n / 50.0 / 200.0;
  } else if (IS("seconds between dives"))
    *v = next_dive_frames() / 50.0;
  else if (IS("dives"))
    *v = dives;
  else if (IS("mothership"))
    *v = boss_on ? 1.0 : 0.0;
  else if (IS("mothership on the field"))
    *v = (bossx >= 0 && bossx + (BOSS_W << 4) <= (FIELD_W << 4)) ? 1.0 : 0.0;
  else if (IS("hits it takes"))
    *v = bosshp;
  else if (IS("mothership speed"))
    *v = (double)boss_speed_px() / FIELD_W;
  else if (IS("seconds between volleys"))
    *v = boss_volley_frames() / 50.0;
  else
    return 0;
  return 1;
}
