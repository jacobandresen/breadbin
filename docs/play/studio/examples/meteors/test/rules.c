/* Meteors' rules (blip-spec's meteors.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define FIELD   65536.0
#define FPS     50.0
#define UNIT_PS (FIELD / FPS)
#define TRIES   4000

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double aim_off;
static int aside; /* how far beside the ship's middle what hits it comes */
static unsigned short first_saucer, came;

/* One large rock, still and out of the way, and no saucer for a long time. */
static void lone_rock(void) {
  int i;
  for (i = 0; i < MAX_ROCKS; ++i) {
    erase_rock((unsigned char)i);
    rsz[i] = 0;
  }
  spawn_rock((unsigned short)lround(0.06 * FIELD),
             (unsigned short)lround(0.94 * FIELD), 3, 0, 0);
  saucer_cd = 60000u;
}

static int put_rock(unsigned short x, unsigned short y, unsigned char sz) {
  int i;
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (rsz[i]) continue;
    rsz[i] = sz;
    rx[i] = x;
    ry[i] = y;
    rvx[i] = 0;
    rvy[i] = 0;
    rvis[i] = 0;
    rock_cap = MAX_ROCKS;
    draw_rock((unsigned char)i);
    return i;
  }
  broken("no room for a rock");
  return 0;
}

static void put_saucer(unsigned char big, unsigned short x, unsigned short y) {
  uon = 1;
  ubig = big;
  ux = x;
  uy = y;
  uvx = 0;
  utimer = 400;
  ufire_t = 250;
  uwave_t = 0;
}

void spec_start(void) {
  tap(1, BB_FIRE);
  first_saucer = saucer_cd;
  lone_rock();
}

void spec_wait(double secs) {
  int n = (int)lround(secs * FPS), there;
  while (n-- > 0) {
    there = uon;
    frames(1);
    if (uon && !there) ++came;
  }
}

static void hold_secs(int stick, double secs) {
  hold(1, stick);
  frames((int)lround(secs * FPS));
  hold(1, 0);
}

static void shoot_rock(unsigned char sz) {
  int i, n;
  unsigned short x = sx;
  unsigned short y = (unsigned short)(sy - (unsigned short)lround(0.2 * FIELD));
  i = put_rock(x, y, sz);
  fire_cd = 0;
  tap(1, BB_FIRE);
  for (n = 0; n < 40; ++n) {
    if (!rsz[i] || rsz[i] != sz || rvx[i] != 0 || rvy[i] != 0) return;
    frames(1);
  }
  broken("the shot hits nothing");
}

static void saucer_shoots(unsigned char big) {
  int k;
  double dx, dy, off;
  invuln = 450;
  aim_off = 0.0;
  for (k = 0; k < 200; ++k) {
    ettl[0] = ettl[1] = 0;
    put_saucer(big, (unsigned short)lround(0.2 * FIELD),
               (unsigned short)lround(0.3 * FIELD));
    ufire_t = 1;
    fly_saucer();
    if (!ettl[0]) broken("saucer did not fire");
    dx = (double)sx - (double)ux;
    dy = (double)sy - (double)uy;
    off = fabs(atan2(dx * evy[0] - dy * evx[0], dx * evx[0] + dy * evy[0]) *
               180.0 / M_PI);
    if (off > aim_off) aim_off = off;
  }
  uon = 0;
}

static double apart(unsigned short x1, unsigned short y1, unsigned short x2,
                    unsigned short y2) {
  double dx = (double)(short)(x1 - x2);
  double dy = (double)(short)(y1 - y2);
  return hypot(dx, dy) / FIELD;
}

static int count_rocks(unsigned char sz) {
  int i, n = 0;
  for (i = 0; i < MAX_ROCKS; ++i) {
    if (!rsz[i]) continue;
    if (!sz || rsz[i] == sz) ++n;
  }
  return n;
}

static double crystals_from(unsigned char sz) {
  int k, hits = 0;
  for (k = 0; k < TRIES; ++k) {
    crttl[0] = crttl[1] = crttl[2] = 0;
    maybe_drop_crystal(32768u, 32768u, sz, 0, 0);
    if (crttl[0] || crttl[1] || crttl[2]) ++hits;
  }
  crttl[0] = crttl[1] = crttl[2] = 0;
  return 100.0 * hits / TRIES;
}

static void rock_speeds(double *lo, double *hi) {
  int k, i;
  double v;
  *lo = 999.0;
  *hi = 0.0;
  for (k = 0; k < 200; ++k) {
    start_wave();
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (!rsz[i]) continue;
      v = hypot((double)rvx[i], (double)rvy[i]) / UNIT_PS;
      if (v < *lo) *lo = v;
      if (v > *hi) *hi = v;
    }
  }
}

int spec_given(const char *words, double v) {
  int i, n = (int)v;
  if (IS("wave")) {
    wave = (unsigned char)n;
    start_wave();
    saucer_cd = 60000u;
  } else if (IS("lives"))
    lives = (unsigned char)n;
  else if (IS("saucers come"))
    saucer_cd = first_saucer;
  else if (IS("score")) {
    score = (unsigned short)lround(v / 10.0);
    next_extra = (unsigned short)(((score / 1000u) + 1u) * 1000u);
  } else if (IS("hits in a row"))
    streak = (unsigned char)n;
  else if (IS("aside"))
    aside = (int)lround(v * FIELD);
  else if (IS("across"))
    sx = (unsigned short)lround(v * FIELD);
  else if (IS("down"))
    sy = (unsigned short)lround(v * FIELD);
  else if (IS("grace"))
    invuln = (unsigned short)lround(v * FPS);
  else if (IS("crystals")) {
    for (i = 0; i < MAX_CRYSTALS; ++i) crttl[i] = 0;
    for (i = 0; i < n && i < MAX_CRYSTALS; ++i) {
      crx[i] = (unsigned short)(4000 + 4000 * i);
      cry[i] = 4000;
      crvx[i] = crvy[i] = 0;
      crttl[i] = CRYSTAL_TTL;
    }
  } else if (IS("rock in the middle"))
    put_rock(32768u, 32768u, 3);
  else if (IS("middle clear"))
    lone_rock();
  else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int k, n = (int)v;
  unsigned char w;
  if (IS("shoot large rock") || IS("shoot medium rock") ||
      IS("shoot small rock")) {
    unsigned char sz = IS("shoot large rock")    ? 3
                       : IS("shoot medium rock") ? 2
                                                 : 1;
    for (k = 0; k < n; ++k) {
      if (k > 0) {
        lone_rock();
        invuln = 450;
      }
      shoot_rock(sz);
    }
  } else if (IS("turn left"))
    hold_secs(BB_LEFT, v);
  else if (IS("turn right"))
    hold_secs(BB_RIGHT, v);
  else if (IS("thrust"))
    hold_secs(BB_UP, v);
  else if (IS("hold fire"))
    hold_secs(BB_FIRE, v);
  else if (IS("shoot into space") || IS("press"))
    tap(1, BB_FIRE);
  else if (IS("shoot every rock")) {
    for (k = 0; k < MAX_ROCKS; ++k) {
      erase_rock((unsigned char)k);
      rsz[k] = 0;
    }
    w = wave;
    put_rock(sx, (unsigned short)(sy - (unsigned short)lround(0.2 * FIELD)), 1);
    fire_cd = 0;
    tap(1, BB_FIRE);
    for (k = 0; k < 40; ++k) {
      if (wave > w) return 1;
      frames(1);
    }
    broken("the shot did not clear the wave");
  } else if (IS("shoot large saucer") || IS("shoot small saucer")) {
    put_saucer(IS("shoot large saucer") ? 1 : 0, sx,
               (unsigned short)(sy - (unsigned short)lround(0.2 * FIELD)));
    fire_cd = 0;
    tap(1, BB_FIRE);
    for (k = 0; k < 40; ++k) {
      if (!uon) return 1;
      frames(1);
    }
    broken("the shot missed the saucer");
  } else if (IS("large saucer shoots") || IS("small saucer shoots")) {
    saucer_shoots(IS("large saucer shoots") ? 1 : 0);
  } else if (IS("saucer comes"))
    spawn_saucer();
  else if (IS("fly through crystal") || IS("crystal fades")) {
    while (n--) {
      for (k = 0; crttl[k]; ++k)
        if (k == MAX_CRYSTALS - 1) broken("no room for a crystal");
      crx[k] = IS("crystal fades") ? 4000 : sx;
      cry[k] = IS("crystal fades") ? 4000 : sy;
      crvx[k] = crvy[k] = 0;
      crttl[k] = IS("crystal fades") ? 1 : 50;
      frames(1);
    }
  } else if (IS("safe jump")) {
    for (k = 0; k < 100; ++k) {
      tap(1, BB_DOWN);
      if (ship_alive) break;
      respawn_ship();
      lives = 3;
      state = STATE_PLAY;
    }
  } else if (IS("rock flies at you")) {
    put_rock(sx, sy, 3);
    frames(1);
  } else if (IS("rock hits you") || IS("saucer hits you") ||
             IS("saucer shot hits you")) {
    invuln = 0;
    if (IS("rock hits you"))
      put_rock(sx, (unsigned short)(sy + aside), 3);
    else if (IS("saucer hits you"))
      put_saucer(1, sx, (unsigned short)(sy + aside));
    else {
      ex[0] = (unsigned short)(sx - 200);
      ey[0] = (unsigned short)(sy + aside);
      evx[0] = 200;
      evy[0] = 0;
      ettl[0] = BULLET_TTL;
    }
    frames(1);
  } else
    return 0;
  return 1;
}

int spec_fact(const char *words, double *v) {
  int i, j, cnt;
  double lo, hi, best_d, d;
  if (IS("lives"))
    *v = lives;
  else if (IS("score"))
    *v = score * 10.0;
  else if (IS("wave"))
    *v = wave;
  else if (IS("rocks"))
    *v = count_rocks(0);
  else if (IS("large rocks"))
    *v = count_rocks(3);
  else if (IS("medium rocks"))
    *v = count_rocks(2);
  else if (IS("small rocks"))
    *v = count_rocks(1);
  else if (IS("large rock across"))
    *v = 2.0 * rock_rad[3] / FIELD;
  else if (IS("medium rock across"))
    *v = 2.0 * rock_rad[2] / FIELD;
  else if (IS("small rock across"))
    *v = 2.0 * rock_rad[1] / FIELD;
  else if (IS("across"))
    *v = sx / FIELD;
  else if (IS("down"))
    *v = sy / FIELD;
  else if (IS("heading")) {
    d = fmod(round(sang * 360.0 / FIELD), 360.0);
    if (d < 0) d += 360.0;
    *v = d;
  } else if (IS("speed"))
    *v = hypot(svx / 4.0, svy / 4.0) / UNIT_PS;
  else if (IS("grace"))
    *v = invuln / FPS;
  else if (IS("seconds you last standing still")) {
    cnt = 0;
    for (i = 0; i < 200; ++i) {
      j = wave;
      start_game();
      wave = (unsigned char)j;
      start_wave();
      for (j = 0; j < 3000 && ship_alive; ++j, ++cnt) frames(1);
    }
    *v = cnt / FPS / 200.0;
  } else if (IS("ship"))
    *v = ship_alive ? 1.0 : 0.0;
  else if (IS("times"))
    *v = streak_mult();
  else if (IS("shots")) {
    cnt = 0;
    for (i = 0; i < MAX_SHOTS; ++i)
      if (bttl[i]) ++cnt;
    *v = cnt;
  } else if (IS("shot down")) {
    for (i = 0; i < MAX_SHOTS; ++i)
      if (bttl[i]) {
        *v = by[i] / FIELD;
        return 1;
      }
    return 0;
  } else if (IS("nearest rock")) {
    best_d = 9.0;
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (!rsz[i]) continue;
      d = apart(rx[i], ry[i], sx, sy);
      if (d < best_d) best_d = d;
    }
    *v = best_d;
  } else if (IS("nearest two halves")) {
    best_d = 9.0;
    for (i = 0; i < MAX_ROCKS; ++i) {
      if (rsz[i] != 1 && rsz[i] != 2) continue;
      for (j = 0; j < i; ++j) {
        if (rsz[j] != 1 && rsz[j] != 2) continue;
        d = apart(rx[i], ry[i], rx[j], ry[j]);
        if (d < best_d) best_d = d;
      }
    }
    *v = best_d;
  } else if (IS("slowest rock") || IS("fastest rock")) {
    rock_speeds(&lo, &hi);
    *v = IS("slowest rock") ? lo : hi;
  } else if (IS("crystals")) {
    cnt = 0;
    for (i = 0; i < MAX_CRYSTALS; ++i)
      if (crttl[i]) ++cnt;
    *v = cnt;
  } else if (IS("crystals in a hundred large rocks"))
    *v = crystals_from(3);
  else if (IS("crystals in a hundred medium rocks"))
    *v = crystals_from(2);
  else if (IS("crystals in a hundred small rocks"))
    *v = crystals_from(1);
  else if (IS("ships lost in a hundred jumps")) {
    cnt = 0;
    for (i = 0; i < TRIES * 10; ++i) {
      ship_alive = 1;
      lives = 3;
      state = STATE_PLAY;
      hyperspace();
      if (!ship_alive) ++cnt;
    }
    *v = 100.0 * cnt / (TRIES * 10);
  } else if (IS("saucer"))
    *v = uon ? 1.0 : 0.0;
  else if (IS("saucers that came"))
    *v = came;
  else if (IS("saucer shots")) {
    cnt = 0;
    for (i = 0; i < MAX_ESHOTS; ++i)
      if (ettl[i]) ++cnt;
    *v = cnt;
  } else if (IS("saucer shot speed")) {
    for (i = 0; i < MAX_ESHOTS; ++i) {
      if (ettl[i]) {
        *v = hypot((double)evx[i], (double)evy[i]) / UNIT_PS;
        return 1;
      }
    }
    return 0;
  } else if (IS("aim off"))
    *v = aim_off;
  else if (IS("soonest saucer"))
    *v = saucer_spawn_min(wave) / FPS;
  else if (IS("latest saucer"))
    *v = saucer_spawn_max(wave) / FPS;
  else if (IS("seconds between saucer shots"))
    *v = saucer_fire_cd(wave) / FPS;
  else if (IS("small saucers in a hundred")) {
    cnt = 0;
    for (i = 0; i < TRIES; ++i) {
      spawn_saucer();
      if (!ubig) ++cnt;
    }
    uon = 0;
    *v = 100.0 * cnt / TRIES;
  } else if (IS("game over"))
    *v = state == STATE_OVER ? 1.0 : 0.0;
  else
    return 0;
  return 1;
}
