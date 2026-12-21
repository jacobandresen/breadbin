/* enemies.c - walkers, hoppers, ghosts, clever monsters, moods, sweets, shots, and the skull. */
#include "bubbler.h"

unsigned char ekind[MAX_ENEMIES], enemy_cap, sw_cnt, sh_cnt;
unsigned char esx[MAX_ENEMIES], esy[MAX_ENEMIES];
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
  dx = px[0] - x;
  dy = py[0] - y;
  d0 = (unsigned long)(long)dx * (unsigned long)(long)dx +
       (unsigned long)(long)dy * (unsigned long)(long)dy;
  dx = px[1] - x;
  dy = py[1] - y;
  d1 = (unsigned long)(long)dx * (unsigned long)(long)dx +
       (unsigned long)(long)dy * (unsigned long)(long)dy;
  return d1 < d0 ? 1 : 0;
}

static unsigned char spd_round;
static unsigned char spd_lut[10];

static void refresh_spd_lut(void) {
  static const unsigned char base[5] = {22, 25, 36, 26, 22};
  unsigned char p = round_pace(round_no), j, s;
  spd_round = round_no;
  for (j = 0; j < 5; ++j) {
    s = (unsigned char)(((unsigned int)base[j] * p + 50u) / 100u);
    spd_lut[j] = s;
    spd_lut[j + 5] = (unsigned char)(((unsigned int)s * 4u + 1u) / 3u);
  }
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
  enemy_cap = 0;
  sw_cnt = 0;
  sh_cnt = 0;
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
    esx[i] = TO_SX_U8(x);
    esy[i] = TO_SY_U8(y);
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
    if (i + 1 > enemy_cap) enemy_cap = (unsigned char)(i + 1);
    return i;
  }
  return MAX_ENEMIES;
}

unsigned char enemies_left(void) {
  unsigned char i, n = 0;
#ifdef BB_TEST
  enemy_cap = MAX_ENEMIES;
#endif
  for (i = 0; i < enemy_cap; ++i) {
    if (ekind[i] != E_NONE) ++n;
  }
#ifdef BB_TEST
  bub_cap = MAX_BUBBLES;
#endif
  for (i = 0; i < bub_cap; ++i) {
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
    ++sw_cnt;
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
    ++sh_cnt;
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

static unsigned char mi;

static void update_monster(void) {
  unsigned char p, b, act, kind;
  int spd, d, dx;

  bx_ = ex[mi];
  by_ = ey[mi];
  bvy_ = evy[mi];
  p = pactive[1] ? nearest_player(bx_, by_) : 0;
  act = eact[mi];
  kind = ekind[mi];
  spd = (int)spd_lut[eangry[mi] ? (unsigned char)(kind + 5) : kind];
  if (round_no >= 4 && ethrow_cd[mi] > 0) --ethrow_cd[mi];

  if (act != ACT_NORMAL) {
    /* Sleeper mood */
    if (act == ACT_SLEEP) {
      if (pactive[p] && bb_abs(px[p] - bx_) < 4 * TILE &&
          bb_abs(py[p] - by_) < 3 * TILE) {
        eact[mi] = ACT_GASP;
        etime[mi] = GASP_FRAMES;
        eflee_after[mi] = 0;
        emood[mi] = MOOD_NONE;
      }
      return;
    }

    /* Gasp */
    if (act == ACT_GASP) {
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) {
        if (eflee_after[mi]) {
          eact[mi] = ACT_FLEE;
          etime[mi] = 75;
          eflee_after[mi] = 0;
          edir[mi] = (px[p] <= bx_) ? 1 : -1;
        } else {
          eact[mi] = ACT_NORMAL;
        }
      }
      return;
    }

    /* Dance */
    if (act == ACT_DANCE) {
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) eact[mi] = ACT_NORMAL;
      return;
    }

    /* Tease (cheeky) */
    if (act == ACT_TEASE) {
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) {
        eact[mi] = ACT_FLEE;
        etime[mi] = FLEE_FRAMES;
        edir[mi] = (px[p] <= bx_) ? 1 : -1;
      }
      return;
    }

    /* Flee */
    if (act == ACT_FLEE) {
      dx = edir[mi] > 0 ? spd : -spd;
      if (body_blocked(dx))
        edir[mi] = -edir[mi];
      else
        bx_ += dx;
      body_fall();
      ex[mi] = bx_;
      ey[mi] = by_;
      evy[mi] = bvy_;
      eground[mi] = bground_;
      if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) {
        if (emood[mi] == MOOD_CHEEKY && !eangry[mi]) {
          eact[mi] = ACT_TEASE;
          etime[mi] = TEASE_FRAMES;
        } else {
          eact[mi] = ACT_NORMAL;
        }
      }
      return;
    }

    /* Crouch (hopper) */
    if (act == ACT_CROUCH) {
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) {
        eact[mi] = ACT_NORMAL;
        edir[mi] = (px[p] < bx_) ? -1 : 1;
        evy[mi] = -240;
        eground[mi] = 0;
      }
      return;
    }

    /* Windup (walker throwing rock) */
    if (act == ACT_WINDUP) {
      if (etime[mi] > 0) --etime[mi];
      if (etime[mi] == 0) {
        eact[mi] = ACT_NORMAL;
        if (round_no >= 4) {
          shot_add(SH_ROCK, bx_, by_, edir[mi] > 0 ? 55 : -55, 0);
        }
      }
      return;
    }
  }

  /* Cheeky mood trigger */
  if (emood[mi] == MOOD_CHEEKY && !eangry[mi]) {
    if (pactive[p] && bb_abs(px[p] - bx_) < 7 * TILE) {
      eact[mi] = ACT_TEASE;
      etime[mi] = TEASE_FRAMES;
      return;
    }
  }

  /* Normal per-kind behavior (E_WALK first as commonest monster) */
  if (kind == E_WALK) {
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    if (eground[mi] && bvy_ == 0 && (by_ & 511) == 0 && by_ >= 0 &&
        (round_no < 4 || ethrow_cd[mi] > 0)) {
      unsigned char row1 =
        (unsigned char)(((unsigned char)((unsigned int)by_ >> 8) >> 1) + 1);
      if (row1 < ROOM_H) {
        int nx;
        unsigned char col =
          (unsigned char)((unsigned int)(bx_ + (TILE >> 1)) >> 8) >> 1;
        unsigned char ecol = (unsigned char)(edir[mi] > 0 ? col + 1 : col - 1);
        dx = edir[mi] > 0 ? spd : -spd;
        nx = bx_ + dx;
        if (nx < 1 * TILE || nx > (ROOM_W - 2) * TILE) {
          edir[mi] = -edir[mi];
          return;
        }
        if (ecol < 1 || ecol > ROOM_W - 2 ||
            (room_grid[row1][ecol] != C_PLAT &&
             room_grid[row1][ecol] != C_SLOPE_L &&
             room_grid[row1][ecol] != C_SLOPE_R &&
             !(room_grid[row1][ecol] == C_TRAP &&
               room_is_solid((int)ecol, (int)row1)))) {
          if (bb_rnd() & 3) {
            edir[mi] = -edir[mi];
            return;
          }
        }
        ex[mi] = bx_ = nx;
        esx[mi] = TO_SX_U8(nx);
        col = (unsigned char)((unsigned int)(nx + (TILE >> 1)) >> 8) >> 1;
        if (col >= 1 && col <= ROOM_W - 2 && room_grid[row1][col] == C_PLAT) {
          return;
        }
      }
    }
    if (round_no >= 4 && eground[mi] && ethrow_cd[mi] == 0 && pactive[p] &&
        bb_abs(py[p] - by_) < TILE + (TILE >> 1)) {
      edir[mi] = (px[p] < bx_) ? -1 : 1;
      eact[mi] = ACT_WINDUP;
      etime[mi] = WINDUP_FRAMES;
      ethrow_cd[mi] = 180;
      return;
    }
    dx = edir[mi] > 0 ? spd : -spd;
    if (eground[mi]) {
      if (body_blocked(dx) || (body_edge(edir[mi]) && (bb_rnd() & 3)))
        edir[mi] = -edir[mi];
      else
        bx_ += dx;
    } else if (dx > 0 ? bx_ + dx <= (ROOM_W - 2) * TILE : bx_ + dx >= TILE) {
      bx_ += dx;
    }
    body_fall();
    ex[mi] = bx_;
    ey[mi] = by_;
    esx[mi] = TO_SX_U8(bx_);
    esy[mi] = TO_SY_U8(by_);
    evy[mi] = bvy_;
    eground[mi] = bground_;
    return;
  }

  if (kind == E_GHOST) {
    d = (spd * 7 + 5) / 10;
    bx_ += edir[mi] > 0 ? d : -d;
    by_ += edy[mi] > 0 ? d : -d;
    if (bx_ < 1 * TILE) {
      bx_ = 1 * TILE;
      edir[mi] = 1;
    }
    if (bx_ > (ROOM_W - 2) * TILE) {
      bx_ = (ROOM_W - 2) * TILE;
      edir[mi] = -1;
    }
    if (by_ < 1 * TILE) {
      by_ = 1 * TILE;
      edy[mi] = 1;
    }
    if (by_ > (ROOM_H - 2) * TILE) {
      by_ = (ROOM_H - 2) * TILE;
      edy[mi] = -1;
    }
    ex[mi] = bx_;
    ey[mi] = by_;
    esx[mi] = TO_SX_U8(bx_);
    esy[mi] = TO_SY_U8(by_);
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    if (round_no >= 5 && eangry[mi] && ethrow_cd[mi] == 0 && pactive[p]) {
      fire_spark(mi, p);
      ethrow_cd[mi] = 180;
    }
    return;
  }

  if (kind == E_HOP) {
    if (eground[mi]) {
      ++etime[mi];
      if (etime[mi] >= (eangry[mi] ? 20u : 40u)) {
        etime[mi] = CROUCH_FRAMES;
        eact[mi] = ACT_CROUCH;
      }
    } else {
      dx = edir[mi] > 0 ? spd : -spd;
      if (!body_blocked(dx))
        bx_ += dx;
      else
        edir[mi] = -edir[mi];
      if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    }
    body_fall();
    ex[mi] = bx_;
    ey[mi] = by_;
    esx[mi] = TO_SX_U8(bx_);
    esy[mi] = TO_SY_U8(by_);
    evy[mi] = bvy_;
    eground[mi] = bground_;
    return;
  }

  if (kind == E_CLEVER) {
    /* Jump over incoming flying bubbles! */
    if (eground[mi]) {
      for (b = 0; b < bub_cap; ++b) {
        if (bstate[b] != B_FLY) continue;
        if (bb_abs(by[b] - by_) < 2 * TILE) {
          if ((bdir[b] > 0 && bx[b] < bx_ && bx_ - bx[b] < 5 * TILE) ||
              (bdir[b] < 0 && bx[b] > bx_ && bx[b] - bx_ < 5 * TILE)) {
            bvy_ = jump;
            eground[mi] = 0;
            ejumped_bub[mi] = 1;
            break;
          }
        }
      }
    }
    dx = edir[mi] > 0 ? spd : -spd;
    if (eground[mi]) {
      if (body_blocked(dx) || (body_edge(edir[mi]) && (bb_rnd() & 3)))
        edir[mi] = -edir[mi];
      else
        bx_ += dx;
    } else if (!body_blocked(dx)) {
      bx_ += dx;
    }
    if ((unsigned int)spd > fastest_spd) fastest_spd = (unsigned int)spd;
    body_fall();
    ex[mi] = bx_;
    ey[mi] = by_;
    esx[mi] = TO_SX_U8(bx_);
    esy[mi] = TO_SY_U8(by_);
    evy[mi] = bvy_;
    eground[mi] = bground_;
    return;
  }
}

void enemies_update(void) {
  unsigned char i, p;
  int dx, dy;
  unsigned long d2;
  unsigned int dist;

  /* Room clock: anger and skull. */
#ifdef BB_TEST
  cur_angry_frames = round_angry_frames(round_no);
  cur_skull_frames = round_skull_frames(round_no);
  sw_cnt = MAX_SWEETS;
  sh_cnt = MAX_SHOTS;
#endif
  ++room_timer;
  if (room_timer == cur_angry_frames) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] != E_NONE) eangry[i] = 1;
    }
  }
  if (!skull_on && room_timer >= cur_skull_frames) {
    skull_spawn();
  }

  /* Update monsters and dragon collisions. */
  if (round_no != spd_round) refresh_spd_lut();
#ifdef BB_TEST
  enemy_cap = MAX_ENEMIES;
#endif
  for (mi = 0; mi < enemy_cap; ++mi) {
    if (ekind[mi] == E_NONE) continue;
    update_monster();
    if (pactive[0] && !pdying[0] && NEAR_TILE(px[0], bx_) &&
        NEAR_TILE(py[0], by_)) {
      player_hit(0);
    }
    if (pactive[1] && !pdying[1] && NEAR_TILE(px[1], bx_) &&
        NEAR_TILE(py[1], by_)) {
      player_hit(1);
    }
  }

  /* Update sweets. */
  if (sw_cnt) {
    for (i = 0; i < MAX_SWEETS; ++i) {
      if (!sw_on[i]) continue;
      bx_ = sw_x[i];
      by_ = sw_y[i];
      bvy_ = sw_vy[i];
      body_fall();
      sw_x[i] = bx_;
      sw_y[i] = by_;
      sw_vy[i] = bvy_;
      ++sw_time[i];
      if (sw_time[i] >= SWEET_LIFE) {
        sw_on[i] = 0;
        if (sw_cnt) --sw_cnt;
        continue;
      }
      for (p = 0; p < 2; ++p) {
        if (!pactive[p] || pdying[p]) continue;
        if (NEAR_TILE(px[p], bx_) && NEAR_TILE(py[p], by_)) {
          phat[p] = 1;
          add_score(
            p, (unsigned int)(50u << (sw_tier[i] > 0 ? sw_tier[i] - 1 : 0)));
          bb_sfx(SFX_YUM);
          sw_on[i] = 0;
          if (sw_cnt) --sw_cnt;
          break;
        }
      }
    }
  }

  /* Update shots (rocks & sparks). */
  if (sh_cnt) {
    for (i = 0; i < MAX_SHOTS; ++i) {
      if (sh_on[i] == SH_NONE) continue;
      sh_x[i] += sh_vx[i];
      sh_y[i] += sh_vy[i];
      ++sh_time[i];
      if (sh_x[i] < 1 * TILE || sh_x[i] > (ROOM_W - 2) * TILE || sh_y[i] < 0 ||
          sh_y[i] >= ROOM_H * TILE || sh_time[i] > 250) {
        sh_on[i] = SH_NONE;
        if (sh_cnt) --sh_cnt;
        continue;
      }
      for (p = 0; p < 2; ++p) {
        if (!pactive[p] || pdying[p]) continue;
        if (NEAR_TILE(px[p], sh_x[i]) && NEAR_TILE(py[p], sh_y[i])) {
          player_hit(p);
          sh_on[i] = SH_NONE;
          if (sh_cnt) --sh_cnt;
          break;
        }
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
      if (NEAR_TILE(px[p], skull_x) && NEAR_TILE(py[p], skull_y)) {
        player_hit(p);
      }
    }
  }
}
