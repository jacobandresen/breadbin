/* bubble.c - blowing, flying, floating, catching, drifting, chain-popping, and bouncing. */
#include "bubbler.h"

unsigned char bstate[MAX_BUBBLES];
int bx[MAX_BUBBLES], by[MAX_BUBBLES];
signed char bdir[MAX_BUBBLES];
unsigned int btime[MAX_BUBBLES];
unsigned char bmon[MAX_BUBBLES];
unsigned char bowner[MAX_BUBBLES];

void bubbles_clear(void) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    bstate[i] = B_NONE;
    bmon[i] = E_NONE;
  }
}

unsigned char bubble_blow(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] != B_NONE) continue;
    bstate[i] = B_FLY;
    bx[i] = px[p];
    by[i] = py[p];
    bdir[i] = pleft[p] ? -1 : 1;
    btime[i] = 0;
    bmon[i] = E_NONE;
    bowner[i] = p;
    bb_sfx(SFX_BLOW);
    return i;
  }
  return MAX_BUBBLES;
}

unsigned char bubble_spawn_float(int x, int y, unsigned char mon_kind) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] != B_NONE) continue;
    bstate[i] = mon_kind ? B_CAUGHT : B_FLOAT;
    bx[i] = x;
    by[i] = y;
    bdir[i] = 0;
    btime[i] = 0;
    bmon[i] = mon_kind;
    bowner[i] = 0;
    return i;
  }
  return MAX_BUBBLES;
}

void bubble_pop_chain(unsigned char idx, unsigned char p) {
  unsigned char q[MAX_BUBBLES];
  int cx[MAX_BUBBLES], cy[MAX_BUBBLES];
  unsigned char qh = 0, qt = 0;
  unsigned char empty_n = 0, caught_n = 0;
  unsigned char cur, j, k;
  unsigned int pts;

  if (idx >= MAX_BUBBLES || bstate[idx] == B_NONE) return;

  q[qt++] = idx;
  if (bstate[idx] == B_CAUGHT) {
    cx[caught_n] = bx[idx];
    cy[caught_n] = by[idx];
    ++caught_n;
  } else {
    ++empty_n;
  }
  bstate[idx] = B_NONE;

  while (qh < qt) {
    cur = q[qh++];
    for (j = 0; j < MAX_BUBBLES; ++j) {
      if (bstate[j] != B_FLOAT && bstate[j] != B_CAUGHT) continue;
      if (bb_abs(bx[j] - bx[cur]) <= (TILE + (TILE >> 1)) &&
          bb_abs(by[j] - by[cur]) <= (TILE + (TILE >> 1))) {
        q[qt++] = j;
        if (bstate[j] == B_CAUGHT) {
          cx[caught_n] = bx[j];
          cy[caught_n] = by[j];
          ++caught_n;
        } else {
          ++empty_n;
        }
        bstate[j] = B_NONE;
      }
    }
  }

  /* Score empty bubbles: 10 points (1 ten) each. */
  if (empty_n) add_score(p, empty_n);

  /* Score caught monsters: 1000, 2000, 4000, 8000, 16000, 16000... and drop sweets. */
  for (k = 0; k < caught_n; ++k) {
    pts = (unsigned int)(100u << (k < 4 ? k : 4));
    add_score(p, pts);
    sweet_add(cx[k], cy[k], (unsigned char)(k < 4 ? k + 1 : 4));
  }
  bb_sfx(SFX_POP);
}

void bubble_update(void) {
  unsigned char i, m, s, p, btn;
  int spd, dx;

  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] == B_NONE) continue;

    if (bstate[i] == B_FLY) {
      bx[i] += (int)bdir[i] * BUB_FLY_SPD;
      if (bx[i] < 1 * TILE) {
        bx[i] = 1 * TILE;
        bstate[i] = B_FLOAT;
        btime[i] = 0;
      } else if (bx[i] > (ROOM_W - 2) * TILE) {
        bx[i] = (ROOM_W - 2) * TILE;
        bstate[i] = B_FLOAT;
        btime[i] = 0;
      }

      /* Bubble stops a shot. */
      for (s = 0; s < MAX_SHOTS; ++s) {
        if (!sh_on[s]) continue;
        if (bb_abs(bx[i] - sh_x[s]) < TILE && bb_abs(by[i] - sh_y[s]) < TILE) {
          sh_on[s] = SH_NONE;
          bstate[i] = B_NONE;
          bb_sfx(SFX_POP);
          break;
        }
      }
      if (bstate[i] == B_NONE) continue;

      /* Catch first monster met on the way out. */
      for (m = 0; m < MAX_ENEMIES; ++m) {
        if (ekind[m] == E_NONE) continue;
        if (bb_abs(bx[i] - ex[m]) < TILE && bb_abs(by[i] - ey[m]) < TILE) {
          bstate[i] = B_CAUGHT;
          bmon[i] = ekind[m];
          bx[i] = ex[m];
          by[i] = ey[m];
          btime[i] = 0;
          enemy_on_caught(m);
          bb_sfx(SFX_CATCH);
          break;
        }
      }
      if (bstate[i] != B_FLY) continue;

      ++btime[i];
      if (btime[i] >= BUB_FLY_FRAMES) {
        bstate[i] = B_FLOAT;
        btime[i] = 0;
      }
      continue;
    }

    /* B_FLOAT or B_CAUGHT */
    spd = (bstate[i] == B_CAUGHT) ? BUB_RISE_CAUGHT : BUB_RISE_EMPTY;
    if (by[i] > 2 * TILE) {
      by[i] -= spd;
      if (by[i] < 2 * TILE) by[i] = 2 * TILE;
    } else {
      dx = 13 * TILE - bx[i];
      if (dx > BUB_DRIFT_SPD) bx[i] += BUB_DRIFT_SPD;
      else if (dx < -BUB_DRIFT_SPD) bx[i] -= BUB_DRIFT_SPD;
      else bx[i] = 13 * TILE;
    }

    /* Floating bubble also stops a shot. */
    for (s = 0; s < MAX_SHOTS; ++s) {
      if (!sh_on[s]) continue;
      if (bb_abs(bx[i] - sh_x[s]) < TILE && bb_abs(by[i] - sh_y[s]) < TILE) {
        sh_on[s] = SH_NONE;
        if (bstate[i] == B_FLOAT) {
          bstate[i] = B_NONE;
          bb_sfx(SFX_POP);
        }
        break;
      }
    }
    if (bstate[i] == B_NONE) continue;

    ++btime[i];
    if (bstate[i] == B_FLOAT) {
      if (btime[i] >= BUB_EMPTY_LIFE) {
        bstate[i] = B_NONE;
        continue;
      }
    } else {
      if (btime[i] >= round_catch_frames(round_no)) {
        m = enemy_add(bmon[i], bx[i], by[i]);
        if (m < MAX_ENEMIES) eangry[m] = 1;
        bstate[i] = B_NONE;
        continue;
      }
    }

    /* Any touch by a dragon pops the bubble (and touching bubbles). */
    for (p = 0; p < 2; ++p) {
      if (!pactive[p] || pdying[p]) continue;
      if (bb_abs(px[p] - bx[i]) < TILE && bb_abs(py[p] - by[i]) < TILE) {
        if (pvy[p] >= 0 && py[p] < by[i]) {
          btn = (p == 0) ? bb_joy1_now : bb_joy2_now;
          if (btn & BB_UP) {
            pvy[p] = jump;
            bb_sfx(SFX_JUMP);
          }
        }
        bubble_pop_chain(i, p);
        break;
      }
    }
  }
}
