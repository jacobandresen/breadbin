/* enemies.c - walkers, hoppers, ghosts, clever monsters, moods, sweets, shots, and the skull. */
#include "bubbler.h"

unsigned char ekind[MAX_ENEMIES];
int ex[MAX_ENEMIES], ey[MAX_ENEMIES], evy[MAX_ENEMIES];
signed char edir[MAX_ENEMIES], edy[MAX_ENEMIES];
unsigned char eangry[MAX_ENEMIES], eground[MAX_ENEMIES];
unsigned char emood[MAX_ENEMIES], eact[MAX_ENEMIES];
unsigned int etime[MAX_ENEMIES], ethrow_cd[MAX_ENEMIES];
unsigned char eflee_after[MAX_ENEMIES], ejumped_bub[MAX_ENEMIES];

unsigned char sw_on[MAX_SWEETS], sw_tier[MAX_SWEETS];
int sw_x[MAX_SWEETS], sw_y[MAX_SWEETS], sw_vy[MAX_SWEETS];
unsigned int sw_time[MAX_SWEETS];

unsigned char sh_on[MAX_SHOTS];
int sh_x[MAX_SHOTS], sh_y[MAX_SHOTS], sh_vx[MAX_SHOTS], sh_vy[MAX_SHOTS];
unsigned int sh_time[MAX_SHOTS];

unsigned char skull_on;
int skull_x, skull_y;
unsigned int skull_age;
int skull_spd;

unsigned int room_timer;
unsigned int fastest_spd;

static unsigned char nearest_player(int x, int y) {
  unsigned long d0, d1;
  int dx, dy;
  if (!pactive[1]) return 0;
  if (!pactive[0]) return 1;
  dx = px[0] - x; dy = py[0] - y;
  d0 = (unsigned long)(long)dx * (unsigned long)(long)dx + (unsigned long)(long)dy * (unsigned long)(long)dy;
  dx = px[1] - x; dy = py[1] - y;
  d1 = (unsigned long)(long)dx * (unsigned long)(long)dx + (unsigned long)(long)dy * (unsigned long)(long)dy;
  return d1 < d0 ? 1 : 0;
}

static int monster_speed(unsigned char i) {
  unsigned char p = round_pace(round_no);
  int base, spd;
  if (ekind[i] == E_WALK) base = 25;
  else if (ekind[i] == E_HOP) base = 36;
  else if (ekind[i] == E_GHOST) base = 26;
  else base = 22; /* E_CLEVER */
  spd = (int)((base * (int)p + 50) / 100);
  if (eangry[i]) spd = (spd * 4 + 1) / 3;
  return spd;
}

void enemies_clear(void) {
  unsigned char i;
  for (i = 0; i < MAX_ENEMIES; ++i) {
    ekind[i] = E_NONE;
    eangry[i] = 0;
    emood[i] = MOOD_NONE;
    eact[i] = ACT_NORMAL;
    eflee_after[i] = 0;
    ejumped_bub[i] = 0;
  }
  for (i = 0; i < MAX_SWEETS; ++i) sw_on[i] = 0;
  for (i = 0; i < MAX_SHOTS; ++i) sh_on[i] = SH_NONE;
  skull_on = 0;
  skull_age = 0;
  skull_spd = 0;
  room_timer = 0;
  fastest_spd = 0;
}

unsigned char enemy_add(unsigned char kind, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_ENEMIES; ++i) {
    if (ekind[i] != E_NONE) continue;
    ekind[i] = kind;
    ex[i] = x;
    ey[i] = y;
    evy[i] = 0;
    edir[i] = (bb_rnd() & 1) ? 1 : -1;
    edy[i] = (bb_rnd() & 1) ? 1 : -1;
    eangry[i] = 0;
    eground[i] = 1;
    emood[i] = MOOD_NONE;
    eact[i] = ACT_NORMAL;
    etime[i] = 0;
    ethrow_cd[i] = 120 + (bb_rnd() & 63);
    eflee_after[i] = 0;
    ejumped_bub[i] = 0;
    return i;
  }
  return MAX_ENEMIES;
}

unsigned char enemies_left(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_ENEMIES; ++i) {
    if (ekind[i] != E_NONE) ++n;
  }
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] == B_CAUGHT) ++n;
  }
  return n;
}

void enemy_on_caught(unsigned char idx) {
  unsigned char j;
  unsigned char was_dancing = (unsigned char)(eact[idx] == ACT_DANCE);
  ekind[idx] = E_NONE;
  eact[idx] = ACT_NORMAL;
  if (was_dancing) {
    for (j = 0; j < MAX_ENEMIES; ++j) {
      if (ekind[j] != E_NONE && eact[j] == ACT_DANCE) {
        eact[j] = ACT_GASP;
        etime[j] = GASP_FRAMES;
        eflee_after[j] = 1;
      }
    }
  }
}

void sweet_add(int x, int y, unsigned char tier) {
  unsigned char i;
  for (i = 0; i < MAX_SWEETS; ++i) {
    if (sw_on[i]) continue;
    sw_on[i] = 1;
    sw_x[i] = x;
    sw_y[i] = y;
    sw_vy[i] = -60;
    sw_tier[i] = tier;
    sw_time[i] = 0;
    return;
  }
}

unsigned char shot_add(unsigned char kind, int x, int y, int vx, int vy) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i] != SH_NONE) continue;
    sh_on[i] = kind;
    sh_x[i] = x;
    sh_y[i] = y;
    sh_vx[i] = vx;
    sh_vy[i] = vy;
    sh_time[i] = 0;
    return i;
  }
  return MAX_SHOTS;
}

void skull_spawn(void) {
  skull_on = 1;
  skull_x = 13 * TILE;
  skull_y = 2 * TILE;
  skull_age = 0;
  skull_spd = 20;
}

static void fire_spark(unsigned char i, unsigned char p) {
  int dx = px[p] - ex[i];
  int dy = py[p] - ey[i];
  unsigned long d2 = (unsigned long)(long)dx * (unsigned long)(long)dx +
                     (unsigned long)(long)dy * (unsigned long)(long)dy;
  unsigned int dist = bb_isqrt(d2);
  int vx, vy;
  if (dist == 0) dist = 1;
  vx = (int)(((long)dx * 42L) / (long)dist);
  vy = (int)(((long)dy * 42L) / (long)dist);
  shot_add(SH_SPARK, ex[i], ey[i], vx, vy);
}

static void update_monster(unsigned char i) {
  unsigned char p, b;
  int spd, d, dx;

  p = nearest_player(ex[i], ey[i]);
  spd = monster_speed(i);
  if (ethrow_cd[i] > 0) --ethrow_cd[i];

  /* Sleeper mood */
  if (eact[i] == ACT_SLEEP) {
    if (pactive[p] && bb_abs(px[p] - ex[i]) < 4 * TILE && bb_abs(py[p] - ey[i]) < 3 * TILE) {
      eact[i] = ACT_GASP;
      etime[i] = GASP_FRAMES;
      eflee_after[i] = 0;
      emood[i] = MOOD_NONE;
    }
    return;
  }

  /* Gasp */
  if (eact[i] == ACT_GASP) {
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) {
      if (eflee_after[i]) {
        eact[i] = ACT_FLEE;
        etime[i] = 75;
        eflee_after[i] = 0;
        edir[i] = (px[p] <= ex[i]) ? 1 : -1;
      } else {
        eact[i] = ACT_NORMAL;
      }
    }
    return;
  }

  /* Dance */
  if (eact[i] == ACT_DANCE) {
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) eact[i] = ACT_NORMAL;
    return;
  }

  /* Tease (cheeky) */
  if (eact[i] == ACT_TEASE) {
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) {
      eact[i] = ACT_FLEE;
      etime[i] = FLEE_FRAMES;
      edir[i] = (px[p] <= ex[i]) ? 1 : -1;
    }
    return;
  }

  /* Flee */
  if (eact[i] == ACT_FLEE) {
    bx_ = ex[i]; by_ = ey[i]; bvy_ = evy[i];
    dx = (int)edir[i] * spd;
    if (body_blocked(dx)) edir[i] = -edir[i];
    else bx_ += dx;
    body_fall();
    ex[i] = bx_; ey[i] = by_; evy[i] = bvy_; eground[i] = bground_;
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) {
      if (emood[i] == MOOD_CHEEKY && !eangry[i]) {
        eact[i] = ACT_TEASE;
        etime[i] = TEASE_FRAMES;
      } else {
        eact[i] = ACT_NORMAL;
      }
    }
    return;
  }

  /* Cheeky mood trigger */
  if (emood[i] == MOOD_CHEEKY && eact[i] == ACT_NORMAL && !eangry[i]) {
    if (pactive[p] && bb_abs(px[p] - ex[i]) < 7 * TILE) {
      eact[i] = ACT_TEASE;
      etime[i] = TEASE_FRAMES;
      return;
    }
  }

  /* Crouch (hopper) */
  if (eact[i] == ACT_CROUCH) {
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) {
      eact[i] = ACT_NORMAL;
      edir[i] = (px[p] < ex[i]) ? -1 : 1;
      evy[i] = -240;
      eground[i] = 0;
    }
    return;
  }

  /* Windup (walker throwing rock) */
  if (eact[i] == ACT_WINDUP) {
    if (etime[i] > 0) --etime[i];
    if (etime[i] == 0) {
      eact[i] = ACT_NORMAL;
      if (round_no >= 4) {
        shot_add(SH_ROCK, ex[i], ey[i], (int)edir[i] * 55, 0);
      }
    }
    return;
  }

  /* Normal per-kind behavior */
  if (ekind[i] == E_GHOST) {
    d = (spd * 7 + 5) / 10;
    ex[i] += (int)edir[i] * d;
    ey[i] += (int)edy[i] * d;
    if (ex[i] < 1 * TILE) { ex[i] = 1 * TILE; edir[i] = 1; }
    if (ex[i] > (ROOM_W - 2) * TILE) { ex[i] = (ROOM_W - 2) * TILE; edir[i] = -1; }
    if (ey[i] < 1 * TILE) { ey[i] = 1 * TILE; edy[i] = 1; }
    if (ey[i] > (ROOM_H - 2) * TILE) { ey[i] = (ROOM_H - 2) * TILE; edy[i] = -1; }
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    if (round_no >= 5 && eangry[i] && ethrow_cd[i] == 0 && pactive[p]) {
      fire_spark(i, p);
      ethrow_cd[i] = 180;
    }
    return;
  }

  bx_ = ex[i]; by_ = ey[i]; bvy_ = evy[i];

  if (ekind[i] == E_HOP) {
    if (eground[i]) {
      ++etime[i];
      if (etime[i] >= (eangry[i] ? 20u : 40u)) {
        etime[i] = CROUCH_FRAMES;
        eact[i] = ACT_CROUCH;
      }
    } else {
      dx = (int)edir[i] * spd;
      if (!body_blocked(dx)) bx_ += dx;
      else edir[i] = -edir[i];
      if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    }
    body_fall();
    ex[i] = bx_; ey[i] = by_; evy[i] = bvy_; eground[i] = bground_;
    return;
  }

  if (ekind[i] == E_CLEVER) {
    /* Jump over incoming flying bubbles! */
    if (eground[i]) {
      for (b = 0; b < MAX_BUBBLES; ++b) {
        if (bstate[b] != B_FLY) continue;
        if (bb_abs(by[b] - by_) < 2 * TILE) {
          if ((bdir[b] > 0 && bx[b] < bx_ && bx_ - bx[b] < 5 * TILE) ||
              (bdir[b] < 0 && bx[b] > bx_ && bx[b] - bx_ < 5 * TILE)) {
            bvy_ = jump;
            eground[i] = 0;
            ejumped_bub[i] = 1;
            break;
          }
        }
      }
    }
    dx = (int)edir[i] * spd;
    if (eground[i]) {
      if (body_blocked(dx) || (body_edge(edir[i]) && (bb_rnd() & 3))) edir[i] = -edir[i];
      else bx_ += dx;
    } else if (!body_blocked(dx)) {
      bx_ += dx;
    }
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    body_fall();
    ex[i] = bx_; ey[i] = by_; evy[i] = bvy_; eground[i] = bground_;
    return;
  }

  /* E_WALK */
  if (round_no >= 4 && eground[i] && ethrow_cd[i] == 0 && pactive[p] &&
      bb_abs(py[p] - by_) < TILE + (TILE >> 1)) {
    edir[i] = (px[p] < bx_) ? -1 : 1;
    eact[i] = ACT_WINDUP;
    etime[i] = WINDUP_FRAMES;
    ethrow_cd[i] = 180;
    return;
  }
  dx = (int)edir[i] * spd;
  if (eground[i]) {
    if (body_blocked(dx) || (body_edge(edir[i]) && (bb_rnd() & 3))) edir[i] = -edir[i];
    else bx_ += dx;
  } else if (!body_blocked(dx)) {
    bx_ += dx;
  }
  if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
  body_fall();
  ex[i] = bx_; ey[i] = by_; evy[i] = bvy_; eground[i] = bground_;
}

void enemies_update(void) {
  unsigned char i, p;
  int dx, dy;
  unsigned long d2;
  unsigned int dist;

  /* Room clock: anger and skull. */
  ++room_timer;
  if (room_timer == round_angry_frames(round_no)) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] != E_NONE) eangry[i] = 1;
    }
  }
  if (!skull_on && room_timer >= round_skull_frames(round_no)) {
    skull_spawn();
  }

  /* Update monsters and dragon collisions. */
  for (i = 0; i < MAX_ENEMIES; ++i) {
    if (ekind[i] == E_NONE) continue;
    update_monster(i);
    for (p = 0; p < 2; ++p) {
      if (!pactive[p] || pdying[p]) continue;
      if (bb_abs(px[p] - ex[i]) < TILE && bb_abs(py[p] - ey[i]) < TILE) {
        player_hit(p);
      }
    }
  }

  /* Update sweets. */
  for (i = 0; i < MAX_SWEETS; ++i) {
    if (!sw_on[i]) continue;
    bx_ = sw_x[i]; by_ = sw_y[i]; bvy_ = sw_vy[i];
    body_fall();
    sw_x[i] = bx_; sw_y[i] = by_; sw_vy[i] = bvy_;
    ++sw_time[i];
    if (sw_time[i] >= SWEET_LIFE) {
      sw_on[i] = 0;
      continue;
    }
    for (p = 0; p < 2; ++p) {
      if (!pactive[p] || pdying[p]) continue;
      if (bb_abs(px[p] - sw_x[i]) < TILE && bb_abs(py[p] - sw_y[i]) < TILE) {
        add_score(p, (unsigned int)(50u << (sw_tier[i] > 0 ? sw_tier[i] - 1 : 0)));
        phat[p] = 1;
        draw_hud();
        bb_sfx(SFX_YUM);
        sw_on[i] = 0;
        break;
      }
    }
  }

  /* Update shots (rocks & sparks). */
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i] == SH_NONE) continue;
    sh_x[i] += sh_vx[i];
    sh_y[i] += sh_vy[i];
    ++sh_time[i];
    if (sh_x[i] < 1 * TILE || sh_x[i] > (ROOM_W - 2) * TILE ||
        sh_y[i] < 0 || sh_y[i] >= ROOM_H * TILE || sh_time[i] > 250) {
      sh_on[i] = SH_NONE;
      continue;
    }
    for (p = 0; p < 2; ++p) {
      if (!pactive[p] || pdying[p]) continue;
      if (bb_abs(px[p] - sh_x[i]) < TILE && bb_abs(py[p] - sh_y[i]) < TILE) {
        player_hit(p);
        sh_on[i] = SH_NONE;
        break;
      }
    }
  }

  /* Update skull: flies straight through everything at the dragon, faster all the time. */
  if (skull_on) {
    ++skull_age;
    skull_spd = 20 + (int)(skull_age / 30);
    p = nearest_player(skull_x, skull_y);
    if (pactive[p]) {
      dx = px[p] - skull_x;
      dy = py[p] - skull_y;
      d2 = (unsigned long)(long)dx * (unsigned long)(long)dx +
           (unsigned long)(long)dy * (unsigned long)(long)dy;
      dist = bb_isqrt(d2);
      if (dist > (unsigned int)skull_spd) {
        skull_x += (int)(((long)dx * (long)skull_spd) / (long)dist);
        skull_y += (int)(((long)dy * (long)skull_spd) / (long)dist);
      } else {
        skull_x = px[p];
        skull_y = py[p];
      }
    }
    for (p = 0; p < 2; ++p) {
      if (!pactive[p] || pdying[p]) continue;
      if (bb_abs(px[p] - skull_x) < TILE && bb_abs(py[p] - skull_y) < TILE) {
        player_hit(p);
      }
    }
  }
}
